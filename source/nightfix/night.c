/* Added to tetesh's libcp111-hooks.so. What the bridge wants from the phone is in /dev/shmem/aanav.view, six numbers:
 *   night(0/1) width height pictures-per-second kick show
 * 1. Size: the cluster display is offered to the phone with that size instead of 800x480. An iPhone draws 2 pixels per point on every
 *    CarPlay display, so a larger display means smaller signs and more map; the bridge reduces the picture to 800x480 again. The size
 *    in millimetres grows with it: otherwise the phone sees a much finer display of the same size and may enlarge everything again.
 *    What was offered last is left in /dev/shmem/aanav.offer for the log.
 * 2. Night: the display is described as being in night mode, and the phone is told so again by command. The unit itself says it only
 *    for the centre screen. When the kick number changes, "day" and then "night" is sent: apps that missed the first message only
 *    react to a change.
 * 3. Show: when that number changes, showUI is sent once more for a stream that has gone silent (cp.c).
 * 4. Faults of a single picture: the library ends the whole map stream when one picture is damaged or larger than 250000 bytes, and the
 *    phone does not open it again by itself. Such a picture is left out instead (night_rx, night_feed); the library then asks for a
 *    complete picture on its own. Seen in perkthefox/mst2-cluster-nav, which goes on in the same way.
 * Ideas: luka-dev/mib2q-carplay-rgi (display flag as a real boolean, larger display for smaller signs) and Matze89x/mst2d-carplay-aid
 * (command with the display's uuid). Written anew; no code taken over.
 * night_tick runs in the library's worker thread, which already sends showUI and forceKeyFrame for this display. */
#include "aid10_offer.h"
#define HIDDEN __attribute__((visibility("hidden")))
extern HIDDEN int send_command(void *video, const char *type, const char *url);
extern HIDDEN void try_scene(void *video, uint32_t unused, uint64_t now_ns);
extern HIDDEN cp_ref stock_command(const struct cp_cf *cf, const char *type, const char *url);
extern HIDDEN int stock_offer(struct cp_aid10 *offer, void *session, cp_ref info);
extern HIDDEN int lib_open(const char *, int, ...);
extern HIDDEN int lib_read(int, void *, unsigned);
extern HIDDEN int lib_write(int, const void *, unsigned);
extern HIDDEN int lib_close(int);
extern HIDDEN void *lib_dlopen(const char *, int);
extern HIDDEN void *lib_dlsym(void *, const char *);
struct rx { struct cipher *cipher; uint8_t *body; uint32_t capacity, header_used, body_used, body_expected; int fd; uint32_t generation; uint8_t header[128]; };
struct cipher { uint32_t context[71]; int (*update)(void *, const void *, uint32_t, void *); };
struct packet { uint32_t opcode, size; uint64_t timing; };
extern HIDDEN int stock_rx(struct rx *, uint32_t generation, struct packet *);
extern HIDDEN int stock_feed(void *gate, uint32_t generation, uint32_t opcode, const uint8_t *input, uint32_t size, uint64_t pts, uint64_t ms, uint8_t *out, uint32_t capacity, uint32_t *written);
extern HIDDEN int *lib_errno(void);
extern HIDDEN struct { uint32_t last; uint16_t rounds, day; uint32_t kick, show, skip, skip_generation, skipped, reserved; } night_state;       /* 32 bytes, see fix.py */
#define SCENE_URL 0xb0              /* offset in struct video: the address of the map */
#define SCENE_COMMANDS 0x4e0        /* offset in the library's struct video: showUI has gone out */
static const char night_type[] = "setNightMode", day_type[] = { 's', 'e', 't', 'N', 'i', 'g', 'h', 't', 'M', 'o', 'd', 'e', 0 };
static const char view_file[] = "/dev/shmem/aanav.view", offer_file[] = "/dev/shmem/aanav.offer", skipped_file[] = "/dev/shmem/aanav.skipped", show_type[] = "showUI";
struct wish { uint32_t night, width, height, fps, kick, show; int length; char text[48]; };

static cp_ref text(const struct cp_cf *cf, const char *s) { return cf->string(0, s, 0x08000100u); }

__attribute__((noinline)) static int read_wish(struct wish *w)
{
    char *t = w->text;
    uint32_t *to = &w->night;
    int f = lib_open(view_file, 0), n, i, k = 0, digits = 0;
    if (f < 0) return 0;
    n = w->length = lib_read(f, t, sizeof w->text);
    lib_close(f);
    for (i = 0; i < 6; ++i) to[i] = 0;
    for (i = 0; i < n && k < 6; ++i) {
        if (t[i] >= '0' && t[i] <= '9') { to[k] = to[k] * 10u + (uint32_t)(t[i] - '0'); ++digits; }
        else if (digits) { ++k; digits = 0; }
    }
    return k == 6 && w->night <= 1u && w->width >= 800u && w->width <= 2000u && !((w->width | w->height) & 1u) && w->width * 3u == w->height * 5u && w->fps >= 5u && w->fps <= 30u;
}

static cp_ref member(const struct cp_cf *cf, cp_ref from, const char *name)
{
    cp_ref key = text(cf, name), value = key && from && cf->type(from) == cf->dict_type() ? cf->get(from, key) : 0;
    if (key) cf->release(key);
    return value;
}

static void number(const struct cp_cf *cf, cp_ref in, const char *name, uint32_t value)
{
    cp_ref key = text(cf, name);
    if (key) { (void)cf->set_i64(in, key, (int64_t)value); cf->release(key); }
}

/* in place of cp_aid10_offer: the finished description of the cluster display gets the size and the night flag that are wanted */
int night_offer(struct cp_aid10 *offer, void *session, cp_ref info)
{
    static const char sides[4][16] = {"originXPixels", "originYPixels", "widthPixels", "heightPixels"};
    int done = stock_offer(offer, session, info), i, wrong = 0;
    const struct cp_cf *cf = offer->cf;
    struct wish w;
    /* no table of addresses anywhere in this file: nothing would relocate it */
    cp_ref displays, cluster, areas, area, safe, key;
    uint32_t inner[4];
    if (!done || !cf || !read_wish(&w)) return done;
    displays = member(cf, info, "displays");
    if (!displays || cf->type(displays) != cf->array_type() || cf->count(displays) != 2) return done;
    cluster = cf->at(displays, 1);
    areas = member(cf, cluster, "viewAreas");
    if (!areas || cf->type(areas) != cf->array_type() || cf->count(areas) != 1) return done;
    area = cf->at(areas, 0);
    safe = member(cf, area, "safeArea");
    if (!safe) return done;
    if (w.night && (key = text(cf, "nightMode"))) { cf->set(cluster, key, cf->boolean_true); cf->release(key); }
    if ((i = lib_open(offer_file, 0x301, 0666)) >= 0) { (void)lib_write(i, w.text, (unsigned)w.length); lib_close(i); }      /* O_WRONLY | O_CREAT | O_TRUNC */
    if (w.width == 800u) return done;
    for (i = 0; i < 4; ++i) {
        int error = 0;
        key = text(cf, sides[i]);
        if (!key) return done;
        inner[i] = (uint32_t)cf->get_i64(safe, key, &error);
        cf->release(key);
        if (error || inner[i] > 800u) wrong = 1;
        inner[i] = ((inner[i] * w.width + 400u) / 800u) & ~1u;
    }
    if (wrong || inner[0] + inner[2] > w.width || inner[1] + inner[3] > w.height) return done;
    for (i = 0; i < 4; ++i) number(cf, safe, sides[i], inner[i]);
    number(cf, area, sides[2], w.width); number(cf, area, sides[3], w.height);
    number(cf, cluster, sides[2], w.width); number(cf, cluster, sides[3], w.height);
    number(cf, cluster, "widthPhysical", w.width * 193u / 800u); number(cf, cluster, "heightPhysical", w.width * 116u / 800u);
    number(cf, cluster, "maxFPS", w.fps);
    return done;
}

#define CLUSTER_UUID "bc992b19-a90b-4144-948f-080298f37865"
#ifdef AANAV_WHEEL_ZOOM
#include "../zoom/session.h"
extern HIDDEN struct zoom_worker zoom_worker;
_Static_assert(sizeof(struct zoom_worker) <= 96, "zoom state exceeds reserved space");
static const char zoom_in_type[] = "zoom-in", zoom_out_type[] = "zoom-out";

static int zoom_read(const char *path, void *buf, unsigned size)
{
    int fd = lib_open(path, 0x80); /* QNX O_RDONLY | O_NONBLOCK */
    if (fd < 0) return -1;
    int n = lib_read(fd, buf, size);
    lib_close(fd);
    return n;
}

static void wheel_tick(void *video, uint32_t now, int shown)
{
    struct zoom_worker *w = &zoom_worker;
    uint32_t header[ZOOM_HEADER_BYTES / 4];
    char counts[19];
    if (!shown) { w->video = 0; return; }
    if (w->video == video && now - w->poll < 48u) return;
    w->poll = now;
#define FIELD(name) header[__builtin_offsetof(struct aanav_pic, name) / 4]
    int ok = zoom_read(AANAV_PIC_PATH, header, sizeof header) == (int)sizeof header &&
             FIELD(magic) == AANAV_PIC_MAGIC && FIELD(version) == AANAV_PIC_VERSION &&
             FIELD(cp_generation) && FIELD(reading) && FIELD(reading) <= 3;
    int n = ok ? zoom_read(AANAV_ZOOM_PATH, counts, sizeof counts) : -1;
    int dir = zoom_sample(w, now, video, ok ? FIELD(cp_generation) : 0,
                          ok ? FIELD(put) : 0, ok, counts, n);
#undef FIELD
    if (dir != ZOOM_IDLE && send_command(video, dir == ZOOM_IN ? zoom_in_type : zoom_out_type, 0))
        w->baseline = 0;
}
#endif

/* in place of cp_aid10_command: adds what only setNightMode needs */
cp_ref night_command(const struct cp_cf *cf, const char *type, const char *url)
{
#ifdef AANAV_WHEEL_ZOOM
    if (type == zoom_in_type || type == zoom_out_type)
        return zoom_command(cf, CLUSTER_UUID, type == zoom_in_type ? ZOOM_IN : ZOOM_OUT);
#endif
    cp_ref command = stock_command(cf, type, url), params = 0, id, flag, key, value = cf->boolean_true;
    if (!command || (type != night_type && type != day_type)) return command;
    if (type == day_type) {     /* the library itself only keeps "true" */
        void *support = lib_dlopen("libAirPlaySupport.so", 5);      /* RTLD_LAZY | RTLD_NOLOAD */
        cp_ref *no = support ? lib_dlsym(support, "kCFLBooleanFalse") : 0;
        value = no ? *no : 0;
    }
    params = member(cf, command, "params");
    id = text(cf, "displayUUID"); key = text(cf, CLUSTER_UUID); flag = text(cf, "nightMode");
    if (params && id && key && flag && value) { cf->set(params, id, key); cf->set(params, flag, value); }
    else { cf->release(command); command = 0; }
    if (id) cf->release(id);
    if (key) cf->release(key);
    if (flag) cf->release(flag);
    return command;
}

/* in place of try_scene, called on every round of the worker while the phone's map stream is on */
void night_tick(void *video, uint32_t unused, uint64_t now_ns)
{
    uint32_t now = (uint32_t)(now_ns >> 20);    /* about milliseconds */
    int shown = *(const uint32_t *)((const char *)video + SCENE_COMMANDS) != 0;
    struct wish w;
    try_scene(video, unused, now_ns);
#ifdef AANAV_WHEEL_ZOOM
    wheel_tick(video, now, shown);
#endif
    if (!shown) { night_state.rounds = night_state.day = 0; night_state.show = 0; night_state.last = now; return; }   /* a new session: showUI goes first */
    if (now - night_state.last < (night_state.day ? 700u : !night_state.rounds ? 500u : 1000u)) return;
    night_state.last = now;
    if (night_state.day) { night_state.day = 0; (void)send_command(video, night_type, 0); return; }
    if (!read_wish(&w)) { night_state.rounds = 0; return; }
    if (night_state.show != w.show + 1u) {      /* one more than the number; 0 = not looked at in this session */
        int first = !night_state.show;
        night_state.show = w.show + 1u;
        if (!first) { (void)send_command(video, show_type, (const char *)video + SCENE_URL); return; }
    }
    if (!w.night) { night_state.rounds = 0; return; }
    if (!night_state.rounds) night_state.kick = w.kick;
    if (night_state.kick != w.kick) { night_state.kick = w.kick; night_state.day = 1; (void)send_command(video, day_type, 0); return; }
    if (++night_state.rounds == 60u) night_state.rounds = 8u;
    if (night_state.rounds == 1u || night_state.rounds == 3u || night_state.rounds == 5u || night_state.rounds == 8u) (void)send_command(video, night_type, 0);
}

/* three numbers of 8 hex digits for the log: how many, why, how large */
__attribute__((noinline)) static void left_out(uint32_t reason, uint32_t size)
{
    uint32_t v[3];
    char t[27];
    int i, f;
    v[0] = ++night_state.skipped; v[1] = reason; v[2] = size;
    for (i = 0; i < 27; ++i) {
        uint32_t k = i < 9 ? 0u : i < 18 ? 1u : 2u, digit = v[k] >> 28;
        if (i == 8 || i == 17 || i == 26) { t[i] = ' '; continue; }
        t[i] = (char)(digit < 10u ? '0' + digit : 'a' - 10u + digit);
        v[k] <<= 4;
    }
    if ((f = lib_open(skipped_file, 0x301, 0666)) >= 0) { (void)lib_write(f, t, sizeof t); lib_close(f); }
}

/* nothing there yet, or interrupted: come back later */
static int later(int n) { return n < 0 && ((n = *lib_errno()) == 4 || n == 11); }

/* in place of cp111_rx_step: the same, but a picture that is larger than the library's buffer does not end the stream. Its bytes are read
 * and run through the cipher (whole blocks of 16, as one call would do it), and what comes out is an empty picture. */
int night_rx(struct rx *rx, uint32_t generation, struct packet *p)
{
    uint32_t full = rx->capacity & ~15u, size;
    int n;
    if (generation != rx->generation || rx->fd < 0) goto stock;
    if (night_state.skip && night_state.skip_generation == generation) {
        size = full - rx->body_used;
        n = lib_read(rx->fd, rx->body + rx->body_used, size < night_state.skip ? size : night_state.skip);
        if (later(n)) return 0;
        if (n <= 0) goto stock;       /* the stream is over: as always */
        rx->body_used += (uint32_t)n; night_state.skip -= (uint32_t)n;
        if (night_state.skip && rx->body_used < full) return 0;
        if (!rx->header[4] && rx->cipher->update(rx->cipher->context, rx->body, rx->body_used, rx->body)) return -8;
        rx->body_used = 0;
        if (night_state.skip) return 0;
        left_out(1, rx->body_expected);
    } else {
        night_state.skip = 0;
        if (rx->header_used >= sizeof rx->header) goto stock;
        n = lib_read(rx->fd, rx->header + rx->header_used, sizeof rx->header - rx->header_used);
        if (later(n)) return 0;
        if (n <= 0) goto stock;
        rx->header_used += (uint32_t)n;
        if (rx->header_used < sizeof rx->header) return 0;
        size = rx->body_expected = *(const uint32_t *)(const void *)rx->header;
        if (size > 4000000u) return -7;     /* not a picture any more */
        if (size > rx->capacity) { rx->body_used = 0; night_state.skip = size; night_state.skip_generation = generation; }
        if (size) return 0;
    }
    p->opcode = rx->header[4]; p->size = 0; p->timing = 0;      /* the time stamp of the phone is not used by this library */
    rx->header_used = rx->body_used = rx->body_expected = 0;
    return 1;
stock:
    night_state.skip = 0;
    return stock_rx(rx, generation, p);
}

/* in place of cp111_gate_feed: a picture that cannot be used is left out and the next complete one is waited for */
int night_feed(void *gate, uint32_t generation, uint32_t opcode, const uint8_t *input, uint32_t size, uint64_t pts, uint64_t ms, uint8_t *out, uint32_t capacity, uint32_t *written)
{
    int done = stock_feed(gate, generation, opcode, input, size, pts, ms, out, capacity, written);
    if ((uint32_t)(done + 13) > 2u) return done;      /* -11 picture, -12 time stamp, -13 packing; a wrong configuration (-10) still ends the stream */
    ((uint32_t *)gate)[2] = 0;      /* not in step: only a complete picture is taken next */
    *written = 0;
    if (size) left_out((uint32_t)-done, size);
    return 0;
}
