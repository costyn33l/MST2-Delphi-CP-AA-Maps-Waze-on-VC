#ifndef AANAV_NAVSD_ZOOM_H
#define AANAV_NAVSD_ZOOM_H
#include "zoom.h"

/* Input contract from 1mikew's CLUSTER-ZOOM.md. Delphi binding pending.
 * Accept decoded NavSD fields only, never raw CAN frames. Call on the
 * serialized session worker after normal factory event handling. */
enum { NAVSD_MAP_SCALE = 45, SCALE_STEP = 1, SCALE_HOLD = 2, SCALE_STOP = 5 };

struct navsd_zoom {
    struct zoom_state state;
    const struct cp_cf *cf;
    const char *cluster_uuid;
    void *session;
    zoom_submit submit;
};

/* Zero-initialize per display/session. Borrow the UUID for its lifetime.
 * Use live=0 on visibility loss and before releasing the session. */
static inline int navsd_zoom_tick(struct navsd_zoom *z, uint32_t ms, int live)
{
    return zoom_dispatch(&z->state, ms, live, 0, 0, z->cf,
                         z->cluster_uuid, z->session, z->submit);
}

/* step may be a signed Java byte or its unsigned representation.
 * A stop cancels the hold even if the previous step is still present.
 * Ignore unrelated functions. Invalid MapScale pairs cancel pending input. */
static inline int navsd_zoom_event(struct navsd_zoom *z, uint32_t ms, int live,
                                   int function_id, int type, int step)
{
    if (!live) return navsd_zoom_tick(z, ms, 0);
    if (function_id != NAVSD_MAP_SCALE) return 0;
    if (step >= 128 && step <= 255) step -= 256;
    int valid = (type == SCALE_STEP && (step == 1 || step == -1)) ||
                (type == SCALE_HOLD && (step == 127 || step == -128));
    if (type == SCALE_STOP || !valid) step = 0;
    return zoom_dispatch(&z->state, ms, 1, 1, step, z->cf,
                         z->cluster_uuid, z->session, z->submit);
}
#endif
