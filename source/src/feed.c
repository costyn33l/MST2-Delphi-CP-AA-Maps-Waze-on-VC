/* libaanav_feed.so: preloaded into the factory NavigationServer. It sits in front of the call that hands one finished map picture
 * (NV12, 800x480) to the factory encoder. While the bridge offers a fresh phone picture, that picture is copied over the map; in
 * every other case the factory map passes through untouched. Method and first entry address: mst2d-carplay-aid (MIT).
 *
 * The factory makes every fifth picture a key frame. A phone map has far more detail than the factory map, so the coded stream can
 * grow to several times its usual 3 Mbit/s (7 to 12 were measured in a car, close to what the MOST channel can carry). Therefore the
 * size of every coded picture is counted, and once the limit is used up the picture already shown is kept until there is room again. */
#include "dcc_qnx.h"
#include "dcc_runtime_hook.h"
#include "aanav.h"
#include "encode.h"
struct qts { uint32_t sec; int32_t nsec; };
int clock_gettime(int, struct qts *);
int getpid(void);
int snprintf(char *, size_t, const char *, ...);
typedef int (*encode_fn)(void *, uint32_t *, void *, uint32_t);
static encode_fn real_encode;
static struct aanav_pic *volatile pic;
static volatile uint32_t next_try, busy;
static uint32_t held, held_seq, spent_ms;        /* the picture on show; the last time the credit was filled up */
static int32_t credit;                            /* bytes the encoder may still produce before a new picture has to wait */
static struct dcc_hook_diag diag;

static uint32_t ms(void) { struct qts t; uint32_t v; if (clock_gettime(2, &t)) return 0; v = t.sec * 1000u + (uint32_t)t.nsec / 1000000u; return v ? v : 1u; }

static void note(const char *what, uint32_t a, uint32_t b)
{
    char line[120];
    int f, n = snprintf(line, sizeof line, "%u feed %s %u %u\n", (unsigned)ms(), what, (unsigned)a, (unsigned)b);
    if (n <= 0 || n >= (int)sizeof line || (f = open(AANAV_LOG, O_WRONLY | O_CREAT | 0x0008, 0666)) < 0) return;
    (void)write(f, line, (size_t)n);
    close(f);
}

static struct aanav_pic *attach(uint32_t now)
{
    void *view;
    int f;
    if (next_try && (int32_t)(now - next_try) < 0) return 0;
    next_try = now + 1000u;
    if ((f = open(AANAV_PIC_PATH, O_RDWR)) < 0) return 0;
    if (lseek(f, 0, SEEK_END) != (long)sizeof(struct aanav_pic)) { close(f); return 0; }
    view = mmap(0, sizeof(struct aanav_pic), PROT_READ | PROT_WRITE, MAP_SHARED, f, 0);
    close(f);
    if (view == MAP_FAILED) return 0;
    if (((struct aanav_pic *)view)->magic != AANAV_PIC_MAGIC || ((struct aanav_pic *)view)->version != AANAV_PIC_VERSION) { munmap(view, sizeof(struct aanav_pic)); return 0; }
    pic = view;
    pic->reader_pid = (uint32_t)getpid(); pic->hook_step = diag.step; pic->hook_errno = diag.err;
    note("picture memory attached", 0, 0);
    return pic;
}

/* a new picture may be shown: no limit, or credit left. The debt is bounded, so a picture waits one second at most. */
static int room(uint32_t limit, uint32_t now)
{
    uint32_t passed = now - spent_ms;
    int32_t most;
    if (!limit || limit > 100000u) return 1;
    most = (int32_t)(limit / 8u * 400u);
    if (passed > 2000u) passed = 2000u;
    spent_ms = now;
    credit += (int32_t)(limit / 8u * passed);
    if (credit > most) credit = most;
    return credit > 0;
}

static void put(uint32_t *req)
{
    uint32_t now = ms(), alive, r, s, stride, y, tries;
    struct aanav_pic *p = pic;
    uint8_t *d = (uint8_t *)(uintptr_t)req[1];
    int open_now;
    if (!now || (!p && !(p = attach(now)))) return;
    p->encode_ms = now; p->encode_calls += 1u; p->first_bytes = req[2];
    alive = p->alive_ms; r = p->ready;
    if (!aanav_recent(now, alive, AANAV_FRESH_MS) || !r || r > 3u) { p->pass_off += 1u; p->reading = held = 0; return; }
    stride = req[2] / (AANAV_H_ * 3u / 2u);
    if (stride < AANAV_W || stride > 2048u || (stride & 1u) || stride * (AANAV_H_ * 3u / 2u) != req[2]) { p->pass_geometry += 1u; p->reading = held = 0; return; }
    open_now = room(p->limit_kbit, now);
    for (tries = 0; tries < 3u; ++tries) {
        /* the picture on show stays reserved for this side (reading), so the writer never changes it */
        if (held && !open_now && p->seq[held - 1u] == held_seq) { r = held; if (p->ready != held) p->held += 1u; }
        else { r = p->ready; if (!r || r > 3u) break; }
        p->reading = r;
        __sync_synchronize();
        s = p->seq[r - 1u];
        if (!(s & 1u)) {
            const uint8_t *from = p->nv12[r - 1u];
            if (stride == AANAV_W) memcpy(d, from, AANAV_BYTES);
            else for (y = 0; y < AANAV_H_ * 3u / 2u; ++y) memcpy(d + y * stride, from + y * AANAV_W, AANAV_W);
            __sync_synchronize();
            if (p->seq[r - 1u] == s) { p->put += 1u; held = r; held_seq = s; return; }
        }
        p->torn += 1u;
        held = 0;
    }
    p->reading = held = 0;
}

/* rsp of the factory encoder: picture number, bytes taken, bytes produced */
static void count(const uint32_t *req, const uint32_t *rsp)
{
    struct aanav_pic *p = pic;
    uint32_t n;
    int32_t least;
    if (!p || !rsp || rsp[0] != req[0] || rsp[1] != req[2] || !(n = rsp[2]) || n > 1048576u) return;
    p->out_frames += 1u; p->out_bytes += n;
    if (n > p->out_max) p->out_max = n;
    if (!held || !p->limit_kbit || p->limit_kbit > 100000u) return;
    least = -(int32_t)(p->limit_kbit / 8u * 1000u);
    credit -= (int32_t)n;
    if (credit < least) credit = least;
}

static int encode_hook(void *ctx, uint32_t *req, void *rsp, uint32_t timeout)
{
    /* Only one thread at a time. "busy" is the moment when it began: should a thread never come back from the factory function, the next
     * one takes over after three seconds; otherwise the phone's map would be off until the NavigationServer starts again. */
    uint32_t now = ms(), before = busy;
    int rc, mine = req && req[1] && req[2] && now && (!before || !aanav_recent(now, before, 3000u)) && __sync_bool_compare_and_swap(&busy, before, now);
    if (mine && before && pic) pic->unfinished += 1u;
    if (mine) put(req);
    rc = real_encode(ctx, req, rsp, timeout);
    if (mine) { if (!rc) count(req, rsp); (void)__sync_bool_compare_and_swap(&busy, now, 0u); }
    return rc;
}

static int exists(const char *p) { int f = open(p, O_RDONLY); if (f < 0) return 0; close(f); return 1; }

/* where the function lies: at a known place, or searched for in the whole program (then it must exist exactly once) */
static uint32_t find(void)
{
    static const uint32_t places[] = {ENCODE_P0879D, ENCODE_P0867D, ENCODE_P0891D};
    uint32_t text = encode_text((const uint32_t *)(uintptr_t)NAV_BASE), at, found = 0;
    unsigned i;
    if (text < ENCODE_WORDS * 4u) return 0;
    text = NAV_BASE + text - ENCODE_WORDS * 4u;     /* the last place where it could begin */
    for (i = 0; i < sizeof places / sizeof *places; ++i) if (places[i] <= text && encode_is((const uint32_t *)(uintptr_t)places[i])) return places[i];
    for (at = NAV_BASE; at <= text; at += 4u) if (*(const uint32_t *)(uintptr_t)at == encode_head[0] && encode_is((const uint32_t *)(uintptr_t)at)) { if (found) return 0; found = at; }
    if (found) note("picture function found by its code at", found, 0);
    return found;
}

void aanav_feed_init(void)
{
    void *self = dlopen(0, RTLD_LAZY);
    uint32_t at;
    /* only inside the NavigationServer: a child process inherits the preload, its memory at this address is something else */
    if (!self || !dlsym(self, "_ZTV24EV_GetNavSWVersionNumber")) return;
    if (exists(AANAV_OFF_RAM) || exists(AANAV_OFF_FLASH)) return;
    if (!(at = find())) { note("another NavigationServer, nothing changed", 0, 0); return; }
    real_encode = (encode_fn)dcc_runtime_hook_install_ex(dcc_qnx_mem_ops(), (void *)(uintptr_t)at, (void *)encode_hook, encode_head, DCC_ARM32_COPY_TWO, 0u, 1, &diag);
    note(real_encode ? "hook in place, step/errno" : "hook refused, step/errno", diag.step, diag.err);
}
