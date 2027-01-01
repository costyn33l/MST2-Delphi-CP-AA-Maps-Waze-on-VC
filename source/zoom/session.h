#ifndef AANAV_ZOOM_SESSION_H
#define AANAV_ZOOM_SESSION_H
#include "zoom.h"
#include "counts.h"
#include "../src/aanav.h"

/* Only read the header, never copy frames into the session worker. */
#define ZOOM_HEADER_BYTES __builtin_offsetof(struct aanav_pic, pad)
struct zoom_worker {
    struct zoom_state state;
    void *video;
    uint32_t poll, generation, put, advanced, sampled, in, out;
    int moving, baseline;
    uint32_t repeated;
    int hold, remaining;
};

static inline int zoom_sample(struct zoom_worker *w, uint32_t now, void *video,
                              uint32_t generation, uint32_t put, int reading,
                              const char *buf, int n)
{
    if (!video || !generation || !reading || w->video != video ||
        w->generation != generation || now - w->sampled >= 500u) {
        w->video = video;
        w->generation = reading ? generation : 0;
        w->put = put;
        w->moving = w->baseline = 0;
    }
    w->sampled = now;
    /* Check the previous frame before a resumed encoder refreshes advanced. */
    if (w->moving && now - w->advanced >= 500u)
        w->moving = w->baseline = 0;
    if (w->put != put) {
        w->put = put;
        w->advanced = now;
        w->moving = 1;
    }
    unsigned in, out;
    if (!w->moving || !zoom_counts(buf, n, &in, &out)) {
        w->baseline = 0;
        w->remaining = 0;
        return zoom_next(&w->state, now, 0, 0, 0);
    }
    unsigned up = in - w->in, down = out - w->out;
    w->in = in;
    w->out = out;
    if (!w->baseline || up > 8 || down > 8) {
        w->baseline = 1;
        w->remaining = 0;
        return zoom_next(&w->state, now, 0, 0, 0);
    }
    int delta = (int)up - (int)down;
    int hold = buf[8] == '+' ? 1 : buf[8] == '-' ? -1 : 0;
    /* A marker alone can never arm a hold, including after reconnect. */
    if (up || down) {
        w->hold = hold;
        w->remaining = (hold > 0 && up) || (hold < 0 && down) ? 7 : 0;
        w->repeated = now;
    } else if (hold != w->hold) {
        w->remaining = 0;
    }
    if (!delta) {
        /* 239 ticks at 2^20 ns. Never queue a repeat behind a pending tap. */
        if (w->remaining && now - w->repeated >= 239u && !w->state.pending &&
            (!w->state.sent || now - w->state.last >= ZOOM_INTERVAL_MS)) {
            --w->remaining;
            w->repeated = now;
            return zoom_next(&w->state, now, 1, 1, hold);
        }
        return zoom_next(&w->state, now, 1, 0, 0);
    }
    int step = delta > 0 ? 1 : -1;
    int dir = zoom_next(&w->state, now, 1, 1, step);
    while ((delta -= step) != 0) (void)zoom_next(&w->state, now, 1, 1, step);
    return dir;
}
#endif
