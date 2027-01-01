/* aanav-bridge: takes the phone's Android Auto cluster stream from the capture library (its input ring), decodes it and leaves the
 * newest picture as NV12 800x480 in shared memory, where the feed in the NavigationServer picks it up. It also plays the role of the
 * "controller" that asks the capture library for the cluster projection. Started by the capture library as its codec child. */
#include "q.h"
#include "aanav.h"
#include "bounded_ring.h"
#include "r14_focus_wire.h"
#include "dec.h"
#include "set.h"
#include "view.h"
#include "keep.h"

#define HEADER 40u
enum { T_START = 1, T_RUN, T_DATA, T_STOP };
#define FOCUS_EVERY_MS 200u
#define WATCH_MS 2500u          /* the factory map counts as running this long after its last encoded picture */
#define LINGER_MS 15000u        /* and the phone keeps sending this much longer (menu changes in the cluster) */
#define PUBLISH_MIN_MS 40u

struct aanav_pic *pic;
static struct r14_focus_page *page;
static uint32_t parent;
uint32_t started;
static const char *who = "aa";
static struct {
    uint32_t gens, focus, stops, configs, frames, decoded, waits, rejects, wire, published, skipped, dec_ms, dec_max, conv_max, w, h, au_max;
} st;
static uint8_t config[8192], unit[AA_RING_INPUT_PAYLOAD + sizeof(config)];
static uint32_t config_size;

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

void note(const char *what, uint32_t value)
{
    char line[160];
    static uint32_t total, kept, refill;
    int n, f;
    n = snprintf(line, sizeof line, "%u %s-bridge %s %u\n", (unsigned)(q_ms() - started), who, what, (unsigned)value);
    if (n <= 0 || n >= (int)sizeof line) return;
    if (q_ms() - refill > 600000u) { refill = q_ms(); kept = kept > 40u ? kept - 40u : 0u; }      /* 150 lines at once, 40 more every ten minutes */
    if (kept < 150u) { ++kept; keep_line(line); }
    if (total > 60000u || (f = open(AANAV_LOG, O_WRONLY | O_CREAT | O_APPEND, 0666)) < 0) return;
    (void)write(f, line, (size_t)n);
    close(f);
    total += (uint32_t)n;
}

void *map_file(const char *path, int flags, unsigned mode, size_t bytes, int create)
{
    void *view;
    int f = open(path, flags, mode);
    if (f < 0) return 0;
    if (create ? ftruncate(f, (long)bytes) != 0 : lseek(f, 0, SEEK_END) != (long)bytes) { close(f); return 0; }
    view = mmap(0, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0);
    close(f);
    return view == MAP_FAILED ? 0 : view;
}

/* start time of this process in the form the capture library compares it (procfs information block of QNX 6.5) */
static uint64_t own_start(void)
{
    char path[40];
    uint32_t info[68];
    int f, rc;
    snprintf(path, sizeof path, "/proc/%u/as", (unsigned)getpid());
    if ((f = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0) return 0;
    memset(info, 0, sizeof info);
    rc = devctl(f, 0x41100801, info, sizeof info, 0);
    close(f);
    if (rc || info[0] != (uint32_t)getpid()) return 0;
    return (uint64_t)info[29] << 32 | info[28];
}

/* returns what view_put says about the picture: 1 light, 0 dark, -1 not usable */
int publish(const struct dcc_i420_source *s, uint32_t now, int night)
{
    int light;
    uint32_t i, read = pic->reading, ready = pic->ready;
    uint8_t *d;
    for (i = 0; i < 3u; ++i) if (i + 1u != ready && i + 1u != read) break;
    d = pic->nv12[i];
    pic->seq[i] |= 1u;
    __sync_synchronize();
    light = view_put(d, s, night);
    if (light < 0) { __sync_synchronize(); pic->seq[i] += 1u; return light; }
    __sync_synchronize();
    pic->seq[i] += 1u;
    __sync_synchronize();
    pic->ready = i + 1u;
    pic->published += 1u;
    pic->alive_ms = now;
    ++st.published;
    return light;
}

/* what the factory encoder has produced since the last call, in kbit/s */
uint32_t out_kbit(uint32_t now)
{
    static uint32_t last, before, value;
    uint32_t bytes = pic->out_bytes;
    if (last && now - last >= 500u) value = (bytes - before) * 8u / (now - last);
    if (!last || now - last >= 500u) { last = now; before = bytes; }
    return value;
}

/* what the CarPlay library is to ask the phone for */
struct view_wish wish = {0, -1, 0, -1, 0};
void tell_wish(void)
{
    static char before[48];
    char t[48];
    const struct view_size *v;
    int at = wish.size > wish.cap ? wish.size : wish.cap;
    v = &view_sizes[at < 0 ? 0 : at < VIEW_SIZES ? at : VIEW_SIZES - 1];
    snprintf(t, sizeof t, "%u %u %u %u %u %u\n", wish.night ? 1u : 0u, (unsigned)v->width, (unsigned)v->height, (unsigned)v->fps, (unsigned)wish.kick, (unsigned)wish.show);
    if (strcmp(t, before) && !q_put(AANAV_VIEW, t, 0)) memcpy(before, t, sizeof before);
}

/* the settings can be changed from the green menu at any time */
void refresh_limit(uint32_t now)
{
    static uint32_t last;
    struct settings s;
    if (last && now - last < 3000u) return;
    last = now;
    /* The card may have come up later than the programs, so its off switch is looked at here as well, but only in the first minutes: a card
     * that is slow to answer (the maps are on one) would hold up the pictures. */
    if (now - started < AANAV_CONFIRM_MS + 60000u && (q_exists("/sdc1/aanav-off") || q_exists("/sdc0/aanav-off"))) { note("switched off by the card", 0); (void)q_put(AANAV_OFF_RAM, "card\n", 0); }
    set_load(&s);
    pic->limit_kbit = (uint32_t)s.limit;
    if (who[0] == 'a') return;      /* Android Auto has settings of its own */
    if (wish.cap < 0) {
        char c = 0;
        int f = open(AANAV_CAP, O_RDONLY);
        if (f >= 0) { if (read(f, &c, 1) != 1) c = 0; close(f); }
        wish.cap = c > '0' && c < '0' + VIEW_SIZES ? c - '0' : 0;
    }
    if (wish.size >= 0 && wish.size != s.cpdpi) { wish.cap = 0; (void)unlink(AANAV_CAP); }     /* chosen anew: tried again */
    wish.night = !s.theme; wish.size = s.cpdpi;
    tell_wish();
}

static void status(const char *state, uint32_t generation, uint32_t now, const struct aa_ring_snapshot *s)
{
    char t[1100];
    int n = snprintf(t, sizeof t,
        "aanav " AANAV_VERSION " aa up=%u state=%s gen=%u ring=%u/%u gens=%u focus=%u stops=%u configs=%u frames=%u decoded=%u waits=%u rejects=%u wire=%u "
        "published=%u skipped=%u size=%ux%u au_max=%u dec_ms=%u dec_max=%u conv_max=%u | nav pid=%u hook=%u/%u calls=%u age=%u put=%u off=%u geom=%u torn=%u bytes=%u | out kbit=%u max=%u held=%u limit=%u\n",
        (unsigned)(now - started), state, (unsigned)generation, (unsigned)s->state, (unsigned)s->available, (unsigned)st.gens,
        (unsigned)st.focus, (unsigned)st.stops, (unsigned)st.configs, (unsigned)st.frames, (unsigned)st.decoded, (unsigned)st.waits, (unsigned)st.rejects,
        (unsigned)st.wire, (unsigned)st.published, (unsigned)st.skipped, (unsigned)st.w, (unsigned)st.h, (unsigned)st.au_max,
        (unsigned)(st.frames ? st.dec_ms / st.frames : 0u), (unsigned)st.dec_max, (unsigned)st.conv_max, (unsigned)pic->reader_pid, (unsigned)pic->hook_step,
        (unsigned)pic->hook_errno, (unsigned)pic->encode_calls, (unsigned)(pic->encode_ms ? now - pic->encode_ms : 0xffffffffu), (unsigned)pic->put,
        (unsigned)pic->pass_off, (unsigned)pic->pass_geometry, (unsigned)pic->torn, (unsigned)pic->first_bytes,
        (unsigned)out_kbit(now), (unsigned)pic->out_max, (unsigned)pic->held, (unsigned)pic->limit_kbit);
    int f;
    if (n <= 0) return;
    if (n >= (int)sizeof t) n = (int)sizeof t - 1;
    if ((f = open(AANAV_STATUS, O_WRONLY | O_CREAT | O_TRUNC, 0666)) < 0) return;
    (void)write(f, t, (size_t)n);
    close(f);
}

static void focus(uint32_t generation, uint32_t epoch, uint32_t now, uint32_t command)
{
    struct r14_focus_request r = {parent, generation, epoch, now, command};
    r14_focus_write(page, &r);
}

int starts_with_sps(const uint8_t *p, uint32_t n)
{
    uint32_t i;
    for (i = 0; i + 4u < n && i < 64u; ++i)
        if (!p[i] && !p[i + 1u] && p[i + 2u] == 1u) { uint32_t t = p[i + 3u] & 31u; if (t == 7u) return 1; if (t != 9u) return 0; }
    return 0;
}

/* one coded picture: AA_RING_PROCESSED or AA_RING_REJECTED */
static uint32_t picture(const uint8_t *data, uint32_t size, uint32_t queued, int *with_config, uint32_t *silent)
{
    static uint32_t last_publish;
    struct dcc_i420_source out;
    uint32_t t0 = q_ms(), t1, t2;
    int rc;
    ++st.frames;
    if (size > st.au_max) st.au_max = size;
    if (*with_config && config_size && !starts_with_sps(data, size)) {
        memcpy(unit, config, config_size);
        memcpy(unit + config_size, data, size);
        data = unit; size += config_size;
    }
    *with_config = 0;
    rc = dec_decode(data, size, &out);
    t1 = q_ms();
    st.dec_ms += t1 - t0;
    if (t1 - t0 > st.dec_max) st.dec_max = t1 - t0;
    if (rc < 0) { ++st.rejects; note("picture refused by the decoder", (uint32_t)-rc); return AA_RING_REJECTED; }
    if (!rc) {
        ++st.waits;
        if (++*silent > 60u) { ++st.rejects; note("no picture from 60 units", 0); return AA_RING_REJECTED; }
        return AA_RING_PROCESSED;
    }
    *silent = 0;
    if (!st.decoded++) note("first picture, width*10000+height", out.width * 10000u + out.height);
    st.w = out.width; st.h = out.height;
    if (queued > 1u && t1 - last_publish < 3u * PUBLISH_MIN_MS) { ++st.skipped; return AA_RING_PROCESSED; }
    out.full = 0;       /* Android Auto: handed on as it is, as always */
    (void)publish(&out, t1, 0);
    last_publish = t2 = q_ms();
    if (t2 - t1 > st.conv_max) st.conv_max = t2 - t1;
    return AA_RING_PROCESSED;
}

int open_pic(void)
{
    pic = map_file(AANAV_PIC_PATH, O_RDWR | O_CREAT, 0666, sizeof *pic, 1);
    if (!pic) { note("picture memory not usable, errno", (uint32_t)q_errno); return -1; }
#ifdef AANAV_WHEEL_ZOOM
    pic->cp_generation = 0;
#endif
    if (pic->magic != AANAV_PIC_MAGIC || pic->version != AANAV_PIC_VERSION) {
        pic->alive_ms = 0; pic->ready = 0; pic->width = AANAV_W; pic->height = AANAV_H_; pic->version = AANAV_PIC_VERSION;
        __sync_synchronize();
        pic->magic = AANAV_PIC_MAGIC;
    }
    return 0;
}

/* two quiet minutes: this start of the unit counts as good */
void confirm_start(uint32_t now)
{
    static int done;
    if (done || now - started < AANAV_CONFIRM_MS) return;
    done = 1;
    note(q_put(AANAV_JOURNAL, "0", 1) ? "start NOT confirmed (journal)" : "start confirmed", 0);
}

int cp_main(uint32_t target, const char *boot_hex);
void guard(const char *name);
int watch(uint32_t target, char *const *args, char *const *env);

int aanav_main(int argc, char **argv, char **env)
{
    struct aa_ring *ring = 0;
    struct aa_ring_snapshot s = {0};
    size_t ring_bytes = aa_ring_size(AA_RING_INPUT_SLOTS, AA_RING_INPUT_PAYLOAD);
    uint64_t boot = 0, start;
    uint32_t generation = 0, phase = 0, epoch = 1, now, last_status = 0, last_focus = 0, last_watch = 0, last_check = 0, silent = 0, pending = 0;
    int i, with_config = 0, focused = 0, have_picture = 0;
    struct aa_ring_record pend = {0};
    started = q_ms();
    if (argc == 4 && !strncmp(argv[1], "--carplay", 9)) {
        uint32_t target = 0;
        const char *p = argv[2];
        while (*p >= '0' && *p <= '9') target = target * 10u + (uint32_t)(*p++ - '0');
        who = "cp";
        if (target <= 1u) return 2;
        if (!strcmp(argv[1], "--carplay")) {
            char *args[] = {argv[0], "--carplay-run", argv[2], argv[3], 0};
            return watch(target, args, env);
        }
        if (strcmp(argv[1], "--carplay-run")) return 2;
        guard("cp");
        return cp_main(target, argv[3]);
    }
    parent = (uint32_t)getppid();
    if (argc != 5 || strcmp(argv[1], "--permanent") || strcmp(argv[2], AA_RING_INPUT_PATH) || aa_ring_parse_boot_hex(argv[4], &boot) != AA_RING_OK || parent <= 1u) return 2;
    if (!q_absent(AANAV_OFF_FLASH) || !q_absent(AANAV_OFF_RAM)) return 0;
    (void)setprio(0, 9);
    guard("aa");
    note("start, parent pid", parent);
    for (i = 0; i < 100 && !ring; ++i) {
        ring = map_file(AA_RING_INPUT_PATH, O_RDWR, 0, ring_bytes, 0);
        if (ring && aa_ring_validate(ring, ring_bytes, boot, AA_RING_INPUT_SLOTS, AA_RING_INPUT_PAYLOAD) != AA_RING_OK) { munmap(ring, ring_bytes); ring = 0; }
        if (!ring) q_sleep(50);
    }
    if (!ring) { note("input ring not usable, errno", (uint32_t)q_errno); return 3; }
    if (open_pic()) return 4;
    if (dec_open(0)) { note("decoder not usable", 0); return 5; }     /* 800x480 only: plain C has always been enough */
    start = own_start();
    if (!start) { note("own start time not readable, errno", (uint32_t)q_errno); return 6; }
    (void)unlink(R14_FOCUS_PATH);
    page = map_file(R14_FOCUS_PATH, O_RDWR | O_CREAT | O_EXCL, 0600, sizeof *page, 1);
    if (!page) { note("focus page not usable, errno", (uint32_t)q_errno); return 7; }
    r14_focus_init(page, boot, (uint32_t)getpid(), start);
    note("ready", 0);
    for (;;) {
        struct aa_ring_record r;
        int rc, watching;
        now = q_ms();
        if (now - last_check >= 250u) {
            last_check = now;
            if ((uint32_t)getppid() != parent || kill((int)parent, 0)) { note("Android Auto ended", 0); break; }
            if (!q_absent(AANAV_OFF_FLASH) || !q_absent(AANAV_OFF_RAM)) { note("switched off", 0); break; }
            confirm_start(now);
            refresh_limit(now);
        }
        rc = aa_ring_snapshot(ring, &s);
        if (rc == AA_RING_RETRY) { q_sleep(1); continue; }
        if (rc != AA_RING_OK || s.boot != boot || s.producer_pid != parent) { note("input ring damaged", 0); break; }
        if ((s.state == AA_RING_ACTIVE ? s.generation : 0u) != generation) {
            generation = s.state == AA_RING_ACTIVE ? s.generation : 0u;
            pic->alive_ms = 0; have_picture = 0;
            dec_flush();
            phase = pending = silent = config_size = 0; with_config = 0;
            if (generation) { ++st.gens; if (st.gens <= 50u) note("phone session, generation", generation); }
            else if (st.gens <= 50u) note("phone session over, reason", s.reason);
            focused = 0;
        }
        /* The phone is asked for its cluster map only while the factory map is being encoded for the cluster. */
        watching = aanav_recent(now, pic->encode_ms, WATCH_MS);
        if (watching) last_watch = now;
        if (generation && !pending && (now - last_focus >= FOCUS_EVERY_MS || !last_focus)) {
            int want = watching || (focused && last_watch && now - last_watch < LINGER_MS);
            last_focus = now;
            if (want) { if (!focused) { focused = 1; ++epoch; ++st.focus; note("map requested, epoch", epoch); } focus(generation, epoch, now, R14_FOCUS); }
            else if (focused) { focused = 0; ++st.stops; pic->alive_ms = 0; note("map no longer needed", 0); focus(generation, epoch, now, R14_FOCUS_STOP); }
        }
        if (generation && have_picture && phase == 2u) pic->alive_ms = now;     /* a map that stands still sends no pictures */
        if (now - last_status >= 1000u) { last_status = now; status(!generation ? "no-phone" : !focused ? "idle" : have_picture ? "map" : "waiting", generation, now, &s); }
        if (pending) {
            rc = aa_ring_consume_completed(ring, &pend, pending);
            if (rc == AA_RING_OK || rc == AA_RING_STALE) pending = 0;   /* stale: the record is drained below as a retired one */
            else if (rc != AA_RING_RETRY) { note("input ring refused a receipt", 0); break; }
            else q_sleep(1);
            continue;
        }
        rc = aa_ring_peek(ring, &r);
        if (rc == AA_RING_EMPTY) { q_sleep(4); continue; }
        if (rc != AA_RING_OK) { note("input ring unreadable", 0); break; }
        if (!generation || r.generation != generation) {
            if (r.generation > s.generation) { q_sleep(1); continue; }
            if (aa_ring_consume(ring, &r) != AA_RING_OK) { note("input ring refused a read", 0); break; }
            continue;
        }
        if (r.kind == AA_RING_DATA && r.size >= HEADER && !memcmp(r.data, "AAS2", 4) && le32(r.data + 4) == aa_ring_boot_tag(boot) &&
            le32(r.data + 8) == generation && le32(r.data + 20) == r.size - HEADER) {
            uint32_t type = le32(r.data + 12), size = r.size - HEADER;
            int timed = le32(r.data + 24) || le32(r.data + 28) || le32(r.data + 32) || le32(r.data + 36);
            if (type == T_START) phase = 1;
            else if (type == T_RUN && phase == 1u) phase = 2;
            else if (type == T_STOP) phase = 3;
            else if (type == T_DATA && phase == 2u && !timed) {
                if (size <= sizeof config) { memcpy(config, r.data + HEADER, size); config_size = size; with_config = 1; ++st.configs; }
            } else if (type == T_DATA && phase == 2u && size) {
                uint32_t before = st.published;
                pend = r;
                pending = picture(r.data + HEADER, size, s.available, &with_config, &silent);
                if (st.published != before) have_picture = 1;
                if (pending == AA_RING_REJECTED) { have_picture = 0; dec_flush(); }     /* the last picture stays until the next one or AANAV_FRESH_MS */
                continue;
            } else if (type == T_DATA && timed) { pend = r; pending = AA_RING_REJECTED; ++st.wire; continue; }
        } else ++st.wire;
        if (r.kind == AA_RING_STOP) phase = 3;
        rc = aa_ring_consume(ring, &r);
        if (rc != AA_RING_OK && rc != AA_RING_RETRY) { note("input ring refused a read", 1); break; }
    }
    pic->alive_ms = 0;
    status("off", 0, q_ms(), &s);
    (void)unlink(R14_FOCUS_PATH);
    return 0;
}
