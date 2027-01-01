#ifndef AANAV_CLUSTER_ZOOM_H
#define AANAV_CLUSTER_ZOOM_H
#include "../nightfix/aid10_offer.h"

/* One zero-initialized controller per serialized CarPlay session. */
struct zoom_state {
    uint32_t started, last;
    int direction, pending, held, sent;
};
enum { ZOOM_IDLE = -1, ZOOM_IN = 0, ZOOM_OUT = 1 };
enum { ZOOM_INTERVAL_MS = 180, ZOOM_TIMEOUT_MS = 2000, ZOOM_QUEUE = 4 };

/* Call with a decoded MapScale event or event=0 on periodic ticks.
 * A zero step is a release, distinct from a tick. Use monotonic ms.
 * Only pass visible=1 while the cluster actually shows the phone map. */
static inline int zoom_next(struct zoom_state *s, uint32_t now, int visible,
                            int event, int steps)
{
    if (!visible || (event && steps != 1 && steps != -1 &&
                     steps != 127 && steps != -128)) {
        *s = (struct zoom_state){0};
        return ZOOM_IDLE;
    }
    if (now - s->started >= ZOOM_TIMEOUT_MS)
        s->held = s->pending = 0;
    if (event) {
        int dir = steps > 0 ? ZOOM_IN : ZOOM_OUT;
        int hold = steps == 127 || steps == -128;
        if ((!s->held && !s->pending) || dir != s->direction || hold != s->held) {
            s->started = now;
            s->pending = 0;
        }
        s->direction = dir;
        s->held = hold;
        if (!hold && s->pending < ZOOM_QUEUE) ++s->pending;
    }
    if (!s->held && !s->pending) return ZOOM_IDLE;
    if (s->sent && now - s->last < ZOOM_INTERVAL_MS) return ZOOM_IDLE;
    if (s->pending) --s->pending;
    s->last = now;
    s->sent = 1;
    return s->direction;
}

/* Return an owned dictionary using AANAV's existing cp_cf interface.
 * The caller supplies the negotiated cluster UUID and owns the session. */
static inline cp_ref zoom_command(const struct cp_cf *cf, const char *uuid, int dir)
{
    if (!cf || !uuid || !*uuid || (dir != ZOOM_IN && dir != ZOOM_OUT)) return 0;
    const char *names[] = {"type", "changeMapZoomLevel", "params",
                           "uuid", uuid, "zoomDirection"};
    cp_ref field[6] = {0}, result = 0;
    cp_ref cmd = cf->dictionary(0, 0, cf->dict_keys, cf->dict_values);
    cp_ref params = cf->dictionary(0, 0, cf->dict_keys, cf->dict_values);
    if (!cmd || !params) goto done;
    for (int i = 0; i < 6; ++i) {
        field[i] = cf->string(0, names[i], 0x08000100u);
        if (!field[i]) goto done;
    }
    if (cf->set_i64(params, field[5], dir)) goto done;
    cf->set(params, field[3], field[4]);
    cf->set(cmd, field[0], field[1]);
    cf->set(cmd, field[2], params);
    result = cmd;
done:
    for (int i = 0; i < 6; ++i) if (field[i]) cf->release(field[i]);
    if (params) cf->release(params);
    if (!result && cmd) cf->release(cmd);
    return result;
}

/* submit borrows the dictionary for this call and returns zero on success.
 * Discard held input on submission failure. Never retry a stale command. */
typedef int (*zoom_submit)(void *session, cp_ref command);
static inline int zoom_dispatch(struct zoom_state *s, uint32_t now, int visible,
                                int event, int steps, const struct cp_cf *cf,
                                const char *uuid, void *session, zoom_submit submit)
{
    int active = visible && session && submit && cf && uuid && *uuid;
    int dir = zoom_next(s, now, active, event, steps);
    if (dir == ZOOM_IDLE) return 0;
    cp_ref cmd = zoom_command(cf, uuid, dir);
    int ok = cmd && submit(session, cmd) == 0;
    if (cmd) cf->release(cmd);
    if (!ok) *s = (struct zoom_state){0};
    return ok ? 1 : -1;
}
#endif
