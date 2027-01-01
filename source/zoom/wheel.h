#ifndef AANAV_WHEEL_ZOOM_H
#define AANAV_WHEEL_ZOOM_H
#include "navsd.h"
#include <fcntl.h>
#include <unistd.h>

/* Independent reader for orzech1994/mst2d-carplay-aid WheelZoom.java.
 * The HMI expands holds into steps. Never generate extra holds here.
 * Zero one reader per session and display. Poll from the session worker
 * instead of supplying direct NavSD events. No HMI producer is installed. */
#include "counts.h"
struct wheel_reader {
    unsigned in, out;
    uint32_t last;
    void *session;
};

static inline int wheel_poll_path(struct wheel_reader *r, struct navsd_zoom *z,
                                  uint32_t ms, int live, const char *path)
{
    char buf[19];
    unsigned in = 0, out = 0;
    if (!live || !z->session || !z->cf || !z->submit ||
        !z->cluster_uuid || !*z->cluster_uuid) goto reset;
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) goto reset;
    ssize_t n = read(fd, buf, sizeof buf);
    close(fd);
    if (!wheel_counts(buf, (int)n, &in, &out)) goto reset;

    /* Discard history after a restart, stale sample or counter rollover.
     * Opposite steps in one sample have no ordering, so cancel pairs. */
    unsigned up = in - r->in, down = out - r->out;
    int baseline = r->session != z->session || ms - r->last >= ZOOM_TIMEOUT_MS ||
                   up > 8 || down > 8;
    *r = (struct wheel_reader){in, out, ms, z->session};
    if (baseline) return navsd_zoom_tick(z, ms, 0);
    int delta = (int)up - (int)down;
    if (!delta) return navsd_zoom_tick(z, ms, 1);
    int result = 0;
    while (delta) {
        int step = delta > 0 ? 1 : -1;
        int rc = navsd_zoom_event(z, ms, 1, NAVSD_MAP_SCALE, SCALE_STEP, step);
        if (rc < 0) return rc;
        result += rc;
        delta -= step;
    }
    return result;

reset:
    *r = (struct wheel_reader){0};
    return navsd_zoom_tick(z, ms, 0);
}

static inline int wheel_poll(struct wheel_reader *r, struct navsd_zoom *z,
                             uint32_t ms, int live)
{
    return wheel_poll_path(r, z, ms, live, WHEEL_ZOOM_PATH);
}
#endif
