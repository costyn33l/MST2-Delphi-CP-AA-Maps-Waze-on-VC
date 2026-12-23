/* The inner loops of view.c, built twice: once in plain C and once with NEON (VIEW_NEON). Both give exactly the same bytes. */
#include "view.h"
#define W 800u
#define DARK 34         /* luma of the background after the change */
#define EDGE 18u        /* slope for whatever lies right beside a strong colour: its soft edge must not turn bright */
#ifndef VIVID
#define VIVID 100u      /* strong colours keep their colour; only those darker than this come half way up to it */
#endif
#ifdef VIEW_NEON
#include <arm_neon.h>
#define TABLE view_rows_neon

static void mix(uint8_t *to, const uint8_t *const rows[VIEW_TAPS], const uint8_t weight[VIEW_TAPS], uint32_t n)
{
    uint32_t x;
    const uint8x8_t a = vdup_n_u8(weight[0]), b = vdup_n_u8(weight[1]), c = vdup_n_u8(weight[2]), d = vdup_n_u8(weight[3]);
    for (x = 0; x < n; x += 16u) {      /* the buffers are longer than n */
        uint8x16_t r0 = vld1q_u8(rows[0] + x), r1 = vld1q_u8(rows[1] + x), r2 = vld1q_u8(rows[2] + x), r3 = vld1q_u8(rows[3] + x);
        uint16x8_t l = vmull_u8(vget_low_u8(r0), a), h = vmull_u8(vget_high_u8(r0), a);
        l = vmlal_u8(l, vget_low_u8(r1), b); h = vmlal_u8(h, vget_high_u8(r1), b);
        l = vmlal_u8(l, vget_low_u8(r2), c); h = vmlal_u8(h, vget_high_u8(r2), c);
        l = vmlal_u8(l, vget_low_u8(r3), d); h = vmlal_u8(h, vget_high_u8(r3), d);
        vst1q_u8(to + x, vcombine_u8(vrshrn_n_u16(l, 8), vrshrn_n_u16(h, 8)));
    }
}

static void narrow(uint8_t *to, const uint8_t *from, const struct view_group *g, uint32_t groups)
{
    for (; groups; --groups, ++g, to += 8) {
        const uint8_t *p = from + g->base;
        uint8x8x4_t t;
        uint16x8_t s;
        t.val[0] = vld1_u8(p); t.val[1] = vld1_u8(p + 8); t.val[2] = vld1_u8(p + 16); t.val[3] = vld1_u8(p + 24);
        s = vmull_u8(vtbl4_u8(t, vld1_u8(g->at[0])), vld1_u8(g->weight[0]));
        s = vmlal_u8(s, vtbl4_u8(t, vld1_u8(g->at[1])), vld1_u8(g->weight[1]));
        s = vmlal_u8(s, vtbl4_u8(t, vld1_u8(g->at[2])), vld1_u8(g->weight[2]));
        s = vmlal_u8(s, vtbl4_u8(t, vld1_u8(g->at[3])), vld1_u8(g->weight[3]));
        vst1_u8(to, vrshrn_n_u16(s, 8));
    }
}

static void zip(uint8_t *to, const uint8_t *u, const uint8_t *v, uint32_t n)
{
    uint32_t x;
    for (x = 0; x < n; x += 16u) { uint8x16x2_t p; p.val[0] = vld1q_u8(u + x); p.val[1] = vld1q_u8(v + x); vst2q_u8(to + 2u * x, p); }
}

static void range(uint8_t *y, uint8_t *uv, uint32_t ny, uint32_t nuv)
{
    const uint8x8_t a = vdup_n_u8(220), b = vdup_n_u8(225);
    const uint16x8_t c = vdupq_n_u16(16 * 256), d = vdupq_n_u16(31 * 128);
    for (; ny; ny -= 16u, y += 16) {
        uint8x16_t v = vld1q_u8(y);
        vst1q_u8(y, vcombine_u8(vrshrn_n_u16(vmlal_u8(c, vget_low_u8(v), a), 8), vrshrn_n_u16(vmlal_u8(c, vget_high_u8(v), a), 8)));
    }
    for (; nuv; nuv -= 16u, uv += 16) {
        uint8x16_t v = vld1q_u8(uv);
        vst1q_u8(uv, vcombine_u8(vrshrn_n_u16(vmlal_u8(d, vget_low_u8(v), b), 8), vrshrn_n_u16(vmlal_u8(d, vget_high_u8(v), b), 8)));
    }
}

/* 0 = plain, 255 = a strong colour. Light areas have to be much stronger to count: water and parks are to become dark. */
static void vivid(uint8_t *to, const uint8_t *y, const uint8_t *uv)
{
    uint32_t x;
    const uint8x8_t mid = vdup_n_u8(128);
    for (x = 0; x < W; x += 16u, to += 8) {
        uint8x8x2_t c = vld2_u8(uv + x);
        uint8x8_t m = vqadd_u8(vabd_u8(c.val[0], mid), vabd_u8(c.val[1], mid));
        uint8x8_t l = vrshrn_n_u16(vpaddlq_u8(vld1q_u8(y + x)), 1), need = vadd_u8(vshrn_n_u16(vmull_u8(vqsub_u8(l, vdup_n_u8(140)), vdup_n_u8(154)), 8), vdup_n_u8(32));
        vst1_u8(to, vqmovn_u16(vmull_u8(vqsub_u8(m, need), vdup_n_u8(12))));
    }
}

/* the largest value among the nine around each point; the rows have one more byte on both sides */
static void spread(uint8_t *to, const uint8_t *a, const uint8_t *b, const uint8_t *c)
{
    uint32_t x;
    for (x = 0; x < W / 2u; x += 16u) {
#define THREE(p) vmaxq_u8(vmaxq_u8(vld1q_u8((p) + x - 1), vld1q_u8((p) + x)), vld1q_u8((p) + x + 1))
        vst1q_u8(to + x, vmaxq_u8(vmaxq_u8(THREE(a), THREE(b)), THREE(c)));
    }
}

/* low: the darkest of the four points that share one colour. Points much lighter than it belong to what lies beside the strong colour. */
static inline uint8x8_t half(uint8x8_t y, uint8x8_t low, uint8x8_t s, uint8x8_t d, const struct view_tone *t)
{
    s = vqsub_u8(s, vqshl_n_u8(vsub_u8(y, low), 2));
    const uint8x8_t ground = vdup_n_u8(t->ground);
    uint8x8_t below = vshrn_n_u16(vmlal_u8(vmull_u8(vdup_n_u8(t->below), vmvn_u8(d)), vdup_n_u8(EDGE), d), 8);
    uint16x8_t up = vshrq_n_u16(vmull_u8(vqsub_u8(y, ground), vdup_n_u8(t->above)), 4), down = vshrq_n_u16(vmull_u8(vqsub_u8(ground, y), below), 6);
    uint8x8_t plain = vqmovn_u16(vaddq_u16(vaddq_u16(up, down), vdupq_n_u16(DARK)));
    uint8x8_t strong = vadd_u8(y, vshr_n_u8(vqsub_u8(vdup_n_u8(VIVID), y), 1));
    uint16x8_t sum = vaddw_u8(vmull_u8(plain, vmvn_u8(s)), plain);
    return vshrn_n_u16(vmlal_u8(sum, strong, s), 8);
}

static void tone(uint8_t *y0, uint8_t *y1, uint8_t *uv, const uint8_t *strong, const uint8_t *near, const struct view_tone *t)
{
    uint32_t x;
    for (x = 0; x < W; x += 16u, y0 += 16, y1 += 16, uv += 16) {
        uint8x8x2_t c = vld2_u8(uv), s2, d2;
        uint8x8_t s = vld1_u8(strong + x / 2u), d = vld1_u8(near + x / 2u), rest = vmvn_u8(s);
        uint8x16_t a = vld1q_u8(y0), b = vld1q_u8(y1), low = vminq_u8(a, b);
        low = vminq_u8(low, vrev16q_u8(low));
        s2 = vzip_u8(s, s); d2 = vzip_u8(d, d);
        vst1q_u8(y0, vcombine_u8(half(vget_low_u8(a), vget_low_u8(low), s2.val[0], d2.val[0], t), half(vget_high_u8(a), vget_high_u8(low), s2.val[1], d2.val[1], t)));
        vst1q_u8(y1, vcombine_u8(half(vget_low_u8(b), vget_low_u8(low), s2.val[0], d2.val[0], t), half(vget_high_u8(b), vget_high_u8(low), s2.val[1], d2.val[1], t)));
        c.val[0] = vqadd_u8(c.val[0], vshr_n_u8(rest, 5));
        c.val[1] = vqsub_u8(c.val[1], vsub_u8(vshr_n_u8(rest, 5), vshr_n_u8(rest, 7)));
        vst2_u8(uv, c);
    }
}
#else
#define TABLE view_rows_c

static void mix(uint8_t *to, const uint8_t *const rows[VIEW_TAPS], const uint8_t weight[VIEW_TAPS], uint32_t n)
{
    uint32_t x;
    const uint8_t *a = rows[0], *b = rows[1], *c = rows[2], *d = rows[3];
    for (x = 0; x < n; ++x) to[x] = (uint8_t)((a[x] * weight[0] + b[x] * weight[1] + c[x] * weight[2] + d[x] * weight[3] + 128u) >> 8);
}

static void narrow(uint8_t *to, const uint8_t *from, const struct view_group *g, uint32_t groups)
{
    uint32_t i;
    for (; groups; --groups, ++g, to += 8) {
        const uint8_t *p = from + g->base;
        for (i = 0; i < 8u; ++i) to[i] = (uint8_t)((p[g->at[0][i]] * g->weight[0][i] + p[g->at[1][i]] * g->weight[1][i] + p[g->at[2][i]] * g->weight[2][i] + p[g->at[3][i]] * g->weight[3][i] + 128u) >> 8);
    }
}

static void zip(uint8_t *to, const uint8_t *u, const uint8_t *v, uint32_t n) { uint32_t x; for (x = 0; x < n; ++x) { to[2u * x] = u[x]; to[2u * x + 1u] = v[x]; } }

static void range(uint8_t *y, uint8_t *uv, uint32_t ny, uint32_t nuv)
{
    uint32_t i;
    for (i = 0; i < ny; ++i) y[i] = (uint8_t)((y[i] * 220u + 16u * 256u + 128u) >> 8);
    for (i = 0; i < nuv; ++i) uv[i] = (uint8_t)((uv[i] * 225u + 31u * 128u + 128u) >> 8);
}

static void vivid(uint8_t *to, const uint8_t *y, const uint8_t *uv)
{
    uint32_t x;
    for (x = 0; x < W; x += 2u) {
        uint32_t u = uv[x], v = uv[x + 1u], m = (u > 128u ? u - 128u : 128u - u) + (v > 128u ? v - 128u : 128u - v), l = (y[x] + y[x + 1u] + 1u) >> 1, need = 32u + ((l > 140u ? l - 140u : 0u) * 154u >> 8);
        if (m > 255u) m = 255u;
        m = m > need ? (m - need) * 12u : 0u;
        to[x / 2u] = (uint8_t)(m > 255u ? 255u : m);
    }
}

static void spread(uint8_t *to, const uint8_t *a, const uint8_t *b, const uint8_t *c)
{
    const uint8_t *row[3] = {a, b, c};
    int x, i, k;
    for (x = 0; x < (int)W / 2; ++x) {
        uint8_t most = 0;
        for (i = 0; i < 3; ++i) for (k = -1; k <= 1; ++k) if (row[i][x + k] > most) most = row[i][x + k];
        to[x] = most;
    }
}

static inline uint8_t half(uint32_t y, uint32_t low, uint32_t s, uint32_t d, const struct view_tone *t)
{
    uint32_t below = (t->below * (255u - d) + EDGE * d) >> 8, plain = DARK + (y > t->ground ? (y - t->ground) * t->above >> 4 : (t->ground - y) * below >> 6), strong = y + ((y < VIVID ? VIVID - y : 0u) >> 1);
    if (plain > 255u) plain = 255u;
    s = s > (y - low) * 4u ? s - (y - low) * 4u : 0u;
    return (uint8_t)((plain * (256u - s) + strong * s) >> 8);
}

static void tone(uint8_t *y0, uint8_t *y1, uint8_t *uv, const uint8_t *strong, const uint8_t *near, const struct view_tone *t)
{
    uint32_t x;
    for (x = 0; x < W; x += 2u) {
        uint32_t u = uv[x], v = uv[x + 1u], s = strong[x / 2u], d = near[x / 2u], rest = 255u - s, low = y0[x];
        if (y0[x + 1u] < low) low = y0[x + 1u];
        if (y1[x] < low) low = y1[x];
        if (y1[x + 1u] < low) low = y1[x + 1u];
        y0[x] = half(y0[x], low, s, d, t); y0[x + 1u] = half(y0[x + 1u], low, s, d, t); y1[x] = half(y1[x], low, s, d, t); y1[x + 1u] = half(y1[x + 1u], low, s, d, t);
        u += rest >> 5; rest = (rest >> 5) - (rest >> 7);
        uv[x] = (uint8_t)(u > 255u ? 255u : u); uv[x + 1u] = (uint8_t)(v > rest ? v - rest : 0u);
    }
}
#endif
const struct view_rows TABLE = {mix, narrow, zip, range, vivid, spread, tone};
