#ifndef AANAV_KEEP_H
#define AANAV_KEEP_H
/* What happened, for later. /dev/shmem is empty again after the ignition was off, and a fault on the road is only looked at at home. So
 * the few lines that matter also go to a small file on the unit's own storage (qnx6, 470 MB free), and on to the card with the logs. */
#include "q.h"
#include "aanav.h"
#define AANAV_HISTORY "/persistence/aanav.log"
#define AANAV_HISTORY_OLD "/persistence/aanav.old"
#define AANAV_HISTORY_MAX 98304
/* "2026-12-25 08:42:07 ", from the unit's clock in UTC; the clock may be wrong after a cold start, so the lines also carry their own time */
static inline int keep_date(char *t, unsigned size)
{
    struct qts now = {0, 0};
    uint32_t days, z, era, doe, yoe, doy, mp, s;
    (void)clock_gettime(0, &now);
    s = now.sec % 86400u; days = now.sec / 86400u;
    z = days + 719468u; era = z / 146097u; doe = z - era * 146097u;
    yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    mp = (5u * doy + 2u) / 153u;
    return snprintf(t, size, "%04u-%02u-%02u %02u:%02u:%02u ", (unsigned)(yoe + era * 400u + (mp >= 10u)), (unsigned)(mp < 10u ? mp + 3u : mp - 9u),
                    (unsigned)(doy - (153u * mp + 2u) / 5u + 1u), (unsigned)(s / 3600u), (unsigned)(s / 60u % 60u), (unsigned)(s % 60u));
}
/* Only the launchers create the file (KEEP_CREATE), so that nothing is left behind after RESTORE by a bridge that is still running. */
#ifndef KEEP_CREATE
#define KEEP_CREATE 0
#endif
/* one write per call; whole = make sure that it is on the storage before going on */
static inline void keep_text(const char *text, unsigned size, int whole)
{
    int f = open(AANAV_HISTORY, O_WRONLY | O_APPEND | (KEEP_CREATE ? O_CREAT : 0), 0666);
    if (f < 0) return;
    if (lseek(f, 0, SEEK_END) > AANAV_HISTORY_MAX) {
        close(f);
        (void)rename(AANAV_HISTORY, AANAV_HISTORY_OLD);
        if ((f = open(AANAV_HISTORY, O_WRONLY | O_CREAT | O_APPEND, 0666)) < 0) return;
    }
    (void)write(f, text, size);
    if (whole) (void)fsync(f);
    close(f);
}
static inline void keep_line(const char *line)
{
    char t[220];
    int n = keep_date(t, sizeof t), k;
    if (n <= 0) return;
    k = snprintf(t + n, sizeof t - (unsigned)n, "%s", line);
    if (k > 0 && n + k < (int)sizeof t) keep_text(t, (unsigned)(n + k), 0);
}
#endif
