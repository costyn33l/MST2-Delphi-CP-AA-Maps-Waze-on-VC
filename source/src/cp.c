/* CarPlay side of the bridge. The capture library in the CarPlay process (tetesh's libcp111-hooks.so) leaves the iPhone's instrument
 * cluster stream in its output ring, one picture per record (40 byte head, then MPEG-TS). Every record is taken at once, so the phone
 * is never held up; it is decoded while the factory map is being encoded for the cluster, and for a minute after that, so that the
 * map is there at once when the cluster comes back to it. */
#include "q.h"
#include "aanav.h"
#include "bounded_ring.h"
#include "cp111_most_wire.h"
#include "r16_wire.h"
#include "dec.h"
#include "set.h"
#include "view.h"
#include "box.h"

extern struct aanav_pic *pic;
extern uint32_t started;
void note(const char *what, uint32_t value);
void *map_file(const char *path, int flags, unsigned mode, size_t bytes, int create);
int publish(const struct dcc_i420_source *s, uint32_t now, int night);
extern int guard_neon;
int open_pic(void);
void confirm_start(uint32_t now);
uint32_t out_kbit(uint32_t now);
void refresh_limit(uint32_t now);

#define WATCH_MS 2500u
#define LINGER_MS 60000u
#define VIDEO_PID 17u
#define KEY_RETRY_MS 1500u
#define QUIET_MS 6000u           /* the phone sends all the time; so long without a picture is unusual */
#define QUIET_MOST_MS 60000u
#define QUIET_LOST 6u            /* questions without an answer until the picture on show is given up */
unsigned alarm(unsigned);

static struct {
    uint32_t full, light, kicks, busy, quiet, skipped, gens, records, keys, unwatched, wait_key, decoded, none, errors, bad, published, asked, dec_ms, dec_max, conv_max, w, h, au_max, queue_max;
} st;
static uint8_t au[AA_RING_OUTPUT_PAYLOAD];

/* the coded picture out of its transport stream packets; 0 = not a picture */
static uint32_t unpack(const uint8_t *ts, uint32_t size)
{
    uint32_t at, n = 0, begun = 0;
    if (!size || size % 188u) return 0;
    for (at = 0; at < size; at += 188u) {
        const uint8_t *p = ts + at;
        uint32_t from = 4u;
        if (p[0] != 0x47) return 0;
        if ((((uint32_t)p[1] & 31u) << 8 | p[2]) != VIDEO_PID || !(p[3] & 0x10)) continue;
        if (p[3] & 0x20) from = 5u + p[4];
        if (from >= 188u) { if (from > 188u) return 0; continue; }
        if (p[1] & 0x40) {
            if (begun || 188u - from < 9u || p[from] || p[from + 1u] || p[from + 2u] != 1u || (p[from + 3u] & 0xf0) != 0xe0) return 0;
            begun = 1;
            from += 9u + p[from + 8u];
            if (from > 188u) return 0;
        } else if (!begun) return 0;
        memcpy(au + n, p + from, 188u - from);
        n += 188u - from;
    }
    return n;
}

static void status(const char *state, uint32_t generation, uint32_t now, uint32_t state_number, uint32_t available)
{
    char t[1100];
    uint32_t seen[3];
    int f, n;
    view_info(seen);
    n = snprintf(t, sizeof t,
        "aanav " AANAV_VERSION " cp up=%u state=%s gen=%u ring=%u/%u gens=%u records=%u keys=%u unwatched=%u wait_key=%u decoded=%u none=%u errors=%u bad=%u published=%u asked=%u "
        "size=%ux%u au_max=%u queue_max=%u dec_ms=%u dec_max=%u conv_max=%u | nav pid=%u hook=%u/%u calls=%u age=%u put=%u off=%u geom=%u torn=%u bytes=%u | out kbit=%u max=%u held=%u limit=%u | view night=%d size=%d cap=%d light=%u kick=%d busy=%u neon=%d full=%u ground=%u panel=%ux%u | quiet=%u skipped=%u shows=%d\n",
        (unsigned)(now - started), state, (unsigned)generation, (unsigned)state_number, (unsigned)available, (unsigned)st.gens, (unsigned)st.records, (unsigned)st.keys,
        (unsigned)st.unwatched, (unsigned)st.wait_key, (unsigned)st.decoded, (unsigned)st.none, (unsigned)st.errors, (unsigned)st.bad, (unsigned)st.published, (unsigned)st.asked,
        (unsigned)st.w, (unsigned)st.h, (unsigned)st.au_max, (unsigned)st.queue_max, (unsigned)(st.decoded ? st.dec_ms / st.decoded : 0u), (unsigned)st.dec_max, (unsigned)st.conv_max,
        (unsigned)pic->reader_pid, (unsigned)pic->hook_step, (unsigned)pic->hook_errno, (unsigned)pic->encode_calls, (unsigned)(pic->encode_ms ? now - pic->encode_ms : 0xffffffffu),
        (unsigned)pic->put, (unsigned)pic->pass_off, (unsigned)pic->pass_geometry, (unsigned)pic->torn, (unsigned)pic->first_bytes,
        (unsigned)out_kbit(now), (unsigned)pic->out_max, (unsigned)pic->held, (unsigned)pic->limit_kbit,
        wish.night, wish.size, wish.cap, (unsigned)st.light, wish.kick, (unsigned)st.busy, guard_neon, (unsigned)st.full, (unsigned)seen[0], (unsigned)seen[1], (unsigned)seen[2],
        (unsigned)st.quiet, (unsigned)st.skipped, wish.show);
    if (n <= 0) return;
    if (n >= (int)sizeof t) n = (int)sizeof t - 1;
    if ((f = open(AANAV_STATUS_CP, O_WRONLY | O_CREAT | O_TRUNC, 0666)) < 0) return;
    (void)write(f, t, (size_t)n);
    close(f);
}

/* The stream has gone silent although it was not ended: the phone is asked for a fresh picture, and when that does not help, to put its map
 * on the cluster display once more. A map that really stands still answers every time; then the questions become rare. */
static struct { uint32_t last, asked, wait, open, since; } quiet;
static void quiet_reset(uint32_t now) { quiet.last = quiet.since = now; quiet.asked = quiet.open = 0; quiet.wait = QUIET_MS; }
static void quiet_heard(uint32_t now)
{
    if (quiet.asked) { quiet.asked = quiet.open = 0; quiet.since = now; if (quiet.wait < QUIET_MOST_MS) quiet.wait *= 2u; }
    else if (now - quiet.last > 2000u) quiet.since = now;
    else if (now - quiet.since > 30000u) quiet.wait = QUIET_MS;
    quiet.last = now;
}
/* 1 = ask for a fresh picture now */
static int quiet_ask(uint32_t now)
{
    if (now - quiet.last < quiet.wait || (quiet.asked && now - quiet.asked < QUIET_MS)) return 0;
    quiet.asked = now; ++quiet.open; ++st.quiet;
    if (quiet.open == 2u) { note("stream silent for ms", now - quiet.last); box_event("the stream has gone silent, ms", now - quiet.last, 0); }
    if (quiet.open == 3u || quiet.open % 10u == 0) { wish.show = (wish.show + 1) % 1000; tell_wish(); note("phone asked to show its map again", quiet.open); }
    return 1;
}

/* pictures the CarPlay library had to leave out (nightfix/night.c), told once each time the number changes */
static void skipped(void)
{
    char t[48];
    uint32_t v[3] = {0, 0, 0}, k = 0;
    int f = open(AANAV_SKIPPED, O_RDONLY), n, i;
    if (f < 0) return;
    n = read(f, t, sizeof t);
    close(f);
    if (n != 27) return;        /* three times 8 hex digits and a space */
    for (i = 0; i < n; ++i) {
        if (t[i] >= '0' && t[i] <= '9') v[k] = v[k] << 4 | (uint32_t)(t[i] - '0');
        else if (t[i] >= 'a' && t[i] <= 'f') v[k] = v[k] << 4 | (uint32_t)(t[i] - 'a' + 10);
        else if (++k == 3u) break;
    }
    if (k < 3u || v[0] == st.skipped) return;
    st.skipped = v[0];
    note("phone picture left out, reason*1000000+bytes", v[1] * 1000000u + (v[2] > 999999u ? 999999u : v[2]));
}

/* once a second: the numbers for the flight recorder, and the moment when the map is gone from the cluster */
static void watch_map(uint32_t now, uint32_t generation, int watching, int have_picture, uint32_t available, uint32_t reason)
{
    static uint32_t shown, gone, since, unfinished;
    char t[112];
    int visible = generation && watching && have_picture;
    (void)snprintf(t, sizeof t, "%u g%u rec%u dec%u err%u q%u busy%u nav%u/%u put%u off%u held%u out%u quiet%u\n", (unsigned)(now - started), (unsigned)generation, (unsigned)st.records,
                   (unsigned)st.decoded, (unsigned)st.errors, (unsigned)available, (unsigned)st.busy, (unsigned)pic->encode_calls, (unsigned)(!pic->encode_ms ? 99999u : aanav_recent(now, pic->encode_ms, 1u) ? 0u : now - pic->encode_ms),
                   (unsigned)pic->put, (unsigned)pic->pass_off, (unsigned)pic->held, (unsigned)out_kbit(now), (unsigned)quiet.open);
    box_second(t);
    if (pic->unfinished != unfinished) { unfinished = pic->unfinished; note("factory encoder never finished a picture, went on without it", unfinished); }
    if (visible) {
        if (gone && shown >= 5u) note("map back in the cluster after ms", now - since);
        ++shown; gone = 0;
        if (shown % 300u == 0) note("map on show, minutes", shown / 60u);
        return;
    }
    if (!gone) since = now;
    if (++gone != 2u || shown < 5u) return;     /* a second of doubt; and never shown = nothing lost */
    if (!generation) { note("map gone: the phone's stream has ended, reason", reason); box_event("map gone, the phone's stream has ended, reason", reason, 1); }
    else if (!watching) { note("map gone: the factory map is not drawn for the cluster, ms", now - pic->encode_ms); box_event("map gone, the factory map is not drawn for the cluster, ms", now - pic->encode_ms, 1); }
    else { note("map gone: no usable picture, errors", st.errors); box_event("map gone, no usable picture, errors", st.errors, 0); }
}

/* Night colours were asked for, but the phone draws a light map: it is told again, a few times and not too often. */
static void remind(uint32_t now, int light)
{
    static uint32_t since, last, times;
    st.light = (uint32_t)light;
    if (!light || !wish.night) { since = 0; if (!light) times = 0; return; }
    if (!since) since = now;
    if (now - since < 3000u || times >= 5u || (times && now - last < 20000u)) return;
    last = now; ++times; ++st.kicks;
    wish.kick = (wish.kick + 1) % 1000;
    tell_wish();
    note("light map, phone reminded of night mode", times);
}

/* The next smaller picture from the next connection of the phone on. */
static void smaller(const char *why, uint32_t value)
{
    int at = wish.size > wish.cap ? wish.size : wish.cap;
    char t[2] = {0, 0};
    if (at < 0 || at >= VIEW_SIZES - 1) return;
    wish.cap = at + 1;
    t[0] = (char)('0' + wish.cap);
    (void)q_put(AANAV_CAP, t, 0);
    tell_wish();
    note(why, value);
}

/* how much of the time goes into the pictures, per 10 s; more than 85 % for half a minute is too much */
static void load(uint32_t now, uint32_t spent)
{
    static uint32_t begin, sum, heavy;
    static int done;
    if (!begin) begin = now;
    sum += spent;
    if (now - begin < 10000u) return;
    st.busy = sum * 100u / (now - begin);
    heavy = st.busy > 85u ? heavy + 1u : 0u;
    begin = now; sum = 0;
    if (heavy < 3u || done || st.w <= AANAV_W) return;
    done = 1;       /* once per run: the phone only takes a new size when it connects again */
    smaller("pictures too large for this unit, smaller ones from the next connection on, percent", st.busy);
}

int cp_main(uint32_t target, const char *boot_hex)
{
    struct aa_ring *ring = 0;
    struct aa_ring_snapshot s;
    size_t bytes = aa_ring_size(CP111_MOST_OUTPUT_SLOTS, AA_RING_OUTPUT_PAYLOAD);
    uint64_t boot;
    uint32_t now, generation = 0, last_check = 0, last_status = 0, last_try = 0, last_ask = 0, need_key = 1, last_publish = 0, last_watch = 0;
    uint32_t gen_ms = 0, gen_decoded = 0, unreadable = 0;
    int have_picture = 0, light = 0, end = AANAV_AGAIN_EXIT;
    if (aa_ring_parse_boot_hex(boot_hex, &boot) != AA_RING_OK) return 2;
    (void)setprio(0, 9);
    note("start, CarPlay pid", target);
    if (open_pic()) return 4;
    guard_neon = q_first(AANAV_NEON) != 'n';
    if (!guard_neon) note("NEON is left alone after a fault", 0);
    view_open(guard_neon);
    if (dec_open(guard_neon)) { note("decoder not usable", 0); return 5; }
    quiet_reset(q_ms());
    for (;;) {
        struct aa_ring_record r;
        struct dcc_i420_source out;
        uint32_t t0, t1, size;
        int rc, watching, wanted, ask;
        now = q_ms();
        if (now - last_check >= 250u) {
            last_check = now;
            (void)alarm(AANAV_HANG_S);      /* if this loop does not come round again: guard.c ends the worker, the next one takes over */
            if (kill((int)target, 0)) { note("CarPlay ended", 0); end = 0; break; }
            if (!q_absent(AANAV_OFF_FLASH) || !q_absent(AANAV_OFF_RAM)) { note("switched off", 0); end = 0; break; }
            confirm_start(now);
            refresh_limit(now);
        }
        if (!ring) {    /* the capture library makes the ring when the first iPhone asks what the unit can do */
            if (now - last_status >= 1000u) { last_status = now; status("no-phone", 0, now, 0, 0); }
            if (last_try && now - last_try < 200u) { q_sleep(50); continue; }
            last_try = now;
            ring = map_file(CP111_MOST_OUTPUT_PATH, O_RDWR, 0, bytes, 0);
            if (ring && (aa_ring_validate(ring, bytes, boot, CP111_MOST_OUTPUT_SLOTS, AA_RING_OUTPUT_PAYLOAD) != AA_RING_OK ||
                         aa_ring_snapshot(ring, &s) != AA_RING_OK || s.producer_pid != target)) { munmap(ring, bytes); ring = 0; }
            if (ring) note("iPhone connected, stream ring attached", 0);
            continue;
        }
        rc = aa_ring_snapshot(ring, &s);
        if (rc == AA_RING_RETRY) { q_sleep(1); continue; }
        if (rc != AA_RING_OK) { note("stream ring damaged", 0); break; }
        if ((s.state == AA_RING_ACTIVE ? s.generation : 0u) != generation) {
            generation = s.state == AA_RING_ACTIVE ? s.generation : 0u;
            if (st.gens) pic->alive_ms = 0;     /* a worker that has just taken over leaves the last picture on show */
            have_picture = 0; need_key = 1; last_ask = 0;
            dec_flush();
            gen_ms = now; gen_decoded = st.decoded;
            quiet_reset(now);
            if (generation) { ++st.gens; if (st.gens <= 50u) note("map stream, generation", generation); }
            else if (st.gens <= 50u) note("map stream over, reason", s.reason);
        }
        watching = aanav_recent(now, pic->encode_ms, WATCH_MS);
        if (watching) last_watch = now;
        wanted = watching || aanav_recent(now, last_watch, LINGER_MS);
        if (generation && have_picture) {
            if (wanted) pic->alive_ms = now;        /* a map that stands still sends no pictures */
            else { pic->alive_ms = 0; have_picture = 0; need_key = 1; }
        }
        ask = generation && watching && quiet_ask(now);     /* only a question: if the phone goes on by itself, its pictures still fit */
        if (ask) {
            if (quiet.open >= QUIET_LOST && have_picture) { have_picture = 0; pic->alive_ms = 0; note("silent for too long, factory map until the phone sends again", quiet.open); }
        }
#ifdef AANAV_WHEEL_ZOOM
        pic->cp_generation = watching && have_picture ? generation : 0;
#endif
        if (generation && !watching) quiet.last = now;
        if (generation && wanted && (ask || (need_key && (!last_ask || now - last_ask >= KEY_RETRY_MS)))) {
            struct qts t;
            last_ask = now;
            if (!clock_gettime(CLOCK_MONOTONIC, &t)) {
                (void)aa_ring_request_recovery(ring, generation, generation, (uint64_t)t.sec * 1000000000u + (uint32_t)t.nsec);
                if (!quiet.asked && st.asked < 20u) note("fresh picture asked for", generation);
                ++st.asked;
            }
        }
        if (gen_ms && (!generation || !wanted)) gen_ms = now;
        /* a stream without a single usable picture for half a minute: perhaps its pictures are too large for the capture library */
        if (gen_ms && generation && st.decoded == gen_decoded && now - gen_ms > 30000u) { gen_ms = 0; smaller("no picture in this stream, a smaller one from the next connection on", generation); }
        load(now, 0);
        if (have_picture) remind(now, light);
        if (s.available > st.queue_max) st.queue_max = s.available;
        if (now - last_status >= 1000u) {
            last_status = now;
            status(!generation ? "no-map" : !watching ? "idle" : have_picture ? "map" : "waiting", generation, now, s.state, s.available);
            skipped();
            watch_map(now, generation, watching, have_picture, s.available, s.reason);
        }
        rc = aa_ring_peek(ring, &r);
        if (rc == AA_RING_EMPTY) { q_sleep(4); continue; }
        if (rc != AA_RING_OK) {
            note("stream ring unreadable, going on with the next picture", unreadable);
            if (++unreadable > 20u) break;
            aa_ring_skip_all(ring); need_key = 1; last_ask = 0;
            continue;
        }
        if (r.generation > s.generation) { q_sleep(1); continue; }
        if (generation && r.generation == generation) {
            ++st.records;
            quiet_heard(now);
            if (r.kind != AA_RING_DATA || r.size <= R16_PES_HEADER || memcmp(r.data, "R16P", 4) || r16_u32(r.data + 4) != R16_SOURCE_CARPLAY ||
                r16_u32(r.data + 8) != generation || r16_u32(r.data + 32) != r.size - R16_PES_HEADER) { ++st.bad; need_key = 1; }
            else {
                int key = (r16_u32(r.data + 36) & R16_FLAG_IDR) != 0;
                if (key) ++st.keys;
                if (!wanted) { ++st.unwatched; need_key = 1; }
                else if (need_key && !key) ++st.wait_key;
                else if (!(size = unpack(r.data + R16_PES_HEADER, r.size - R16_PES_HEADER))) { ++st.bad; need_key = 1; dec_flush(); }
                else {
                    if (size > st.au_max) st.au_max = size;
                    if (key && need_key) dec_flush();
                    t0 = q_ms();
                    rc = dec_decode(au, size, &out);
                    t1 = q_ms();
                    st.dec_ms += t1 - t0;
                    if (t1 - t0 > st.dec_max) st.dec_max = t1 - t0;
                    load(t1, t1 - t0);
                    if (rc < 0) { if (++st.errors <= 20u) note("picture refused by the decoder", (uint32_t)-rc); need_key = 1; have_picture = 0; dec_flush(); }    /* the last picture stays until the next one or AANAV_FRESH_MS */
                    else {
                        need_key = 0;
                        if (!rc) ++st.none;
                        else {
                            if (!st.decoded++) note("first picture, width*10000+height", out.width * 10000u + out.height);
                            st.w = out.width; st.h = out.height; st.full = out.full;
                            if (s.available <= 1u || t1 - last_publish >= 120u) {
                                rc = publish(&out, t1, wish.night);
                                if (rc >= 0) light = rc;
                                ++st.published; have_picture = 1; last_publish = q_ms();
                                if (last_publish - t1 > st.conv_max) st.conv_max = last_publish - t1;
                                load(last_publish, last_publish - t1);
                            }
                        }
                    }
                }
            }
        }
        rc = aa_ring_consume(ring, &r);
        if (rc == AA_RING_STALE) { need_key = 1; continue; }      /* somebody else has taken it: look again */
        if (rc != AA_RING_OK && rc != AA_RING_RETRY) { note("stream ring refused a read", 0); break; }
    }
    (void)alarm(0);
#ifdef AANAV_WHEEL_ZOOM
    pic->cp_generation = 0;
#endif
    if (!end) pic->alive_ms = 0;        /* otherwise the last picture stays until the next worker has one */
    box_flush();
    status("off", 0, q_ms(), 0, 0);
    return end;
}
