#ifndef AANAV_VIEW_H
#define AANAV_VIEW_H
/* The phone's picture made ready for the cluster: reduced to 800x480 (view.c, view_rows.c) and, on request, turned to night colours. */
#include <stdint.h>
#include "dcc_nv12.h"
void view_open(int neon);
/* nv12: 800x480 picture, chroma right behind luma. night: a light map is shown dark. Returns 1 if the phone drew a light map, 0 if a
 * dark one, -1 if the picture cannot be used (nothing sensible written then). */
int view_put(uint8_t *nv12, const struct dcc_i420_source *s, int night);

void view_info(uint32_t seen[3]);       /* for the log: luma of the light background, width and height of the widest panel (0 = none) */

#define VIEW_TAPS 4
struct view_group { uint32_t base; uint8_t at[VIEW_TAPS][8], weight[VIEW_TAPS][8]; };     /* 8 neighbouring points of a row */
struct view_tone { uint8_t ground, above, below; };       /* luma of the light background, slopes on both sides of it */
struct view_rows {
    void (*mix)(uint8_t *to, const uint8_t *const rows[VIEW_TAPS], const uint8_t weight[VIEW_TAPS], uint32_t n);
    void (*narrow)(uint8_t *to, const uint8_t *from, const struct view_group *g, uint32_t groups);
    void (*zip)(uint8_t *to, const uint8_t *u, const uint8_t *v, uint32_t n);
    void (*range)(uint8_t *y, uint8_t *uv, uint32_t ny, uint32_t nuv);     /* 0..255 to 16..235 (240 for chroma) */
    void (*vivid)(uint8_t *to, const uint8_t *y, const uint8_t *uv);     /* how strong the 400 colours of a row are */
    void (*spread)(uint8_t *to, const uint8_t *above, const uint8_t *row, const uint8_t *below);
    void (*tone)(uint8_t *y0, uint8_t *y1, uint8_t *uv, const uint8_t *strong, const uint8_t *near, const struct view_tone *t);     /* two rows of 800 and their chroma */
};
extern const struct view_rows view_rows_c, view_rows_neon;
#endif
