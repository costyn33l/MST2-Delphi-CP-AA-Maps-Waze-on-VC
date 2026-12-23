/* Added to tetesh's libcp111-hooks.so. What the bridge wants from the phone is in /dev/shmem/aanav.view, five numbers:
 *   night(0/1) width height pictures-per-second kick
 * 1. Size: the cluster display is offered to the phone with that size instead of 800x480. An iPhone draws 2 pixels per point on every
 *    CarPlay display, so a larger display means smaller signs and more map; the bridge reduces the picture to 800x480 again. The size
 *    in millimetres grows with it: otherwise the phone sees a much finer display of the same size and may enlarge everything again.
 *    What was offered last is left in /dev/shmem/aanav.offer for the log.
 * 2. Night: the display is described as being in night mode, and the phone is told so again by command. The unit itself says it only
 *    for the centre screen. When the kick number changes, "day" and then "night" is sent: apps that missed the first message only
 *    react to a change.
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
extern HIDDEN struct { uint32_t last; uint16_t rounds, day; uint32_t kick, reserved; } night_state;
#define SCENE_COMMANDS 0x4e0        /* offset in the library's struct video: showUI has gone out */
static const char night_type[] = "setNightMode", day_type[] = { 's', 'e', 't', 'N', 'i', 'g', 'h', 't', 'M', 'o', 'd', 'e', 0 };
static const char view_file[] = "/dev/shmem/aanav.view", offer_file[] = "/dev/shmem/aanav.offer";
struct wish { uint32_t night, width, height, fps, kick; int length; char text[48]; };

static cp_ref text(const struct cp_cf *cf, const char *s) { return cf->string(0, s, 0x08000100u); }

static int read_wish(struct wish *w)
{
    char *t = w->text;
    uint32_t *to = &w->night;
    int f = lib_open(view_file, 0), n, i, k = 0, digits = 0;
    if (f < 0) return 0;
    n = w->length = lib_read(f, t, sizeof w->text);
    lib_close(f);
    for (i = 0; i < 5; ++i) to[i] = 0;
    for (i = 0; i < n && k < 5; ++i) {
        if (t[i] >= '0' && t[i] <= '9') { to[k] = to[k] * 10u + (uint32_t)(t[i] - '0'); ++digits; }
        else if (digits) { ++k; digits = 0; }
    }
    return k == 5 && w->night <= 1u && w->width >= 800u && w->width <= 2000u && !((w->width | w->height) & 1u) && w->width * 3u == w->height * 5u && w->fps >= 5u && w->fps <= 30u;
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

/* in place of cp_aid10_command: adds what only setNightMode needs */
cp_ref night_command(const struct cp_cf *cf, const char *type, const char *url)
{
    cp_ref command = stock_command(cf, type, url), params = 0, id, flag, key, value = cf->boolean_true;
    if (!command || (type != night_type && type != day_type)) return command;
    if (type == day_type) {     /* the library itself only keeps "true" */
        void *support = lib_dlopen("libAirPlaySupport.so", 5);      /* RTLD_LAZY | RTLD_NOLOAD */
        cp_ref *no = support ? lib_dlsym(support, "kCFLBooleanFalse") : 0;
        value = no ? *no : 0;
    }
    params = member(cf, command, "params");
    id = text(cf, "displayUUID"); key = text(cf, "bc992b19-a90b-4144-948f-080298f37865"); flag = text(cf, "nightMode");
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
    if (!shown) { night_state.rounds = night_state.day = 0; night_state.last = now; return; }   /* a new session: showUI goes first */
    if (now - night_state.last < (night_state.day ? 700u : !night_state.rounds ? 500u : 1000u)) return;
    night_state.last = now;
    if (night_state.day) { night_state.day = 0; (void)send_command(video, night_type, 0); return; }
    if (!read_wish(&w) || !w.night) { night_state.rounds = 0; return; }
    if (!night_state.rounds) night_state.kick = w.kick;
    if (night_state.kick != w.kick) { night_state.kick = w.kick; night_state.day = 1; (void)send_command(video, day_type, 0); return; }
    if (++night_state.rounds == 60u) night_state.rounds = 8u;
    if (night_state.rounds == 1u || night_state.rounds == 3u || night_state.rounds == 5u || night_state.rounds == 8u) (void)send_command(video, night_type, 0);
}
