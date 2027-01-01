#ifndef AANAV_WHEEL_COUNTS_H
#define AANAV_WHEEL_COUNTS_H
#define WHEEL_ZOOM_PATH "/dev/shmem/mst2-eu-zoom"
#define AANAV_ZOOM_PATH "/dev/shmem/aanav.zoom"
static inline int zoom_counts(const char *buf, int n, unsigned *in, unsigned *out)
{
    if (n != 18 || (buf[8] != ' ' && buf[8] != '+' && buf[8] != '-') || buf[17] != '\n') return 0;
    *in = *out = 0;
    for (int i = 0; i < 8; ++i) {
        unsigned a = (unsigned)(buf[i] - '0'), b = (unsigned)(buf[i+9] - '0');
        if (a > 9 || b > 9) return 0;
        *in = *in * 10 + a;
        *out = *out * 10 + b;
    }
    return 1;
}
/* Legacy host adapter has no hold marker. */
static inline int wheel_counts(const char *buf, int n, unsigned *in, unsigned *out)
{
    return n == 18 && buf[8] == ' ' && zoom_counts(buf, n, in, out);
}
#endif
