/* The phone's picture made ready for the cluster.
 *
 * Size: an iPhone always draws 2 pixels per point, so the only way to get smaller signs is to ask it for a larger picture and to reduce
 * that here. Every point of the result is the mean of the area it covers, otherwise thin roads and letters would flicker.
 *
 * Night: some apps (Waze) keep their day colours in the cluster whatever the car tells them. A light map is turned dark here: the
 * background becomes dark, whatever differs from it becomes lighter, strong colours (route, own position, warnings) stay as they are.
 * The panel with the next turn is dark with white letters already, so panels like that are looked for and left alone. */
#include "q.h"
#include "view.h"
#define W 800u
#define H 480u
#define CW 100
#define CH 60
#define BLACK 72u       /* darker than this and without colour: a panel */
#define PANELS 6

static const struct view_rows *rows = &view_rows_c;
void view_open(int neon) { rows = neon ? &view_rows_neon : &view_rows_c; }

/* ---- size ---- */
#define WIDEST 2048u
static struct plan { uint32_t from, to; struct view_group groups[W / 8u]; } across[2];      /* luma, chroma */
static uint8_t line[2][WIDEST + 64u], pair[2][W / 2u + 32u];

/* which source points cover result point i, and with which share of 256 */
static uint32_t cover(uint32_t i, uint32_t from, uint32_t to, uint32_t weight[VIEW_TAPS])
{
    uint32_t a = i * from, b = a + from, first = a / to, k, sum = 0, most = 0;     /* in 1/to of a source point */
    for (k = 0; k < VIEW_TAPS; ++k) {
        uint32_t l = (first + k) * to, r = l + to;
        if (l < a) l = a;
        if (r > b) r = b;
        weight[k] = r > l ? ((r - l) * 256u + from / 2u) / from : 0u;
        sum += weight[k];
        if (weight[k] > weight[most]) most = k;
    }
    weight[most] += 256u - sum;
    return first;
}

static void prepare(struct plan *p, uint32_t from, uint32_t to)
{
    uint32_t g, i, k, w[VIEW_TAPS];
    if (p->from == from && p->to == to) return;
    for (g = 0; g < to / 8u; ++g) for (i = 0; i < 8u; ++i) {
        uint32_t first = cover(g * 8u + i, from, to, w);
        if (!i) p->groups[g].base = first;
        for (k = 0; k < VIEW_TAPS; ++k) { p->groups[g].at[k][i] = (uint8_t)(w[k] ? first + k - p->groups[g].base : 0u); p->groups[g].weight[k][i] = (uint8_t)w[k]; }
    }
    p->from = from; p->to = to;
}

static void reduce_row(uint8_t *to, struct plan *p, uint8_t *tmp, const uint8_t *from, uint32_t stride, uint32_t height, uint32_t y, uint32_t rows_out)
{
    const uint8_t *r[VIEW_TAPS];
    uint32_t w[VIEW_TAPS], k, first = cover(y, height, rows_out, w);
    uint8_t w8[VIEW_TAPS];
    for (k = 0; k < VIEW_TAPS; ++k) { r[k] = from + (size_t)(w[k] ? first + k : first) * stride; w8[k] = (uint8_t)w[k]; }
    rows->mix(tmp, r, w8, p->from);
    rows->narrow(to, tmp, p->groups, p->to / 8u);
}

static int size(uint8_t *d, const struct dcc_i420_source *s)
{
    uint32_t y;
    if (s->width == W && s->height == H) {
        for (y = 0; y < H; ++y) memcpy(d + y * W, s->y + (size_t)y * s->y_stride, W);
        for (y = 0; y < H / 2u; ++y) rows->zip(d + (H + y) * W, s->u + (size_t)y * s->u_stride, s->v + (size_t)y * s->v_stride, W / 2u);
        return 0;
    }
    /* every weight has to be below 256, so the picture has to be a little larger; at most 2.5 times, that is 4 points */
    if (s->width * H == s->height * W && s->width >= W + W / 32u && s->width <= W * 5u / 2u && !((s->width | s->height) & 1u)) {
        prepare(&across[0], s->width, W); prepare(&across[1], s->width / 2u, W / 2u);
        for (y = 0; y < H; ++y) reduce_row(d + y * W, &across[0], line[0], s->y, s->y_stride, s->height, y, H);
        for (y = 0; y < H / 2u; ++y) {
            reduce_row(pair[0], &across[1], line[0], s->u, s->u_stride, s->height / 2u, y, H / 2u);
            reduce_row(pair[1], &across[1], line[1], s->v, s->v_stride, s->height / 2u, y, H / 2u);
            rows->zip(d + (H + y) * W, pair[0], pair[1], W / 2u);
        }
        return 0;
    }
    { struct dcc_nv12_target t = {d, W, H, W, H}; return dcc_nv12_fit(&t, s); }
}

/* ---- night ---- */
struct panel { int x0, y0, x1, y1; };       /* in cells of 8x8, both ends included */
static uint8_t cell[CH][CW];                /* 1 = black without colour, 2 = the same and already counted */
static uint16_t queue[CH * CW];
static struct panel panels[PANELS];
static int panel_count, light = -1;
static uint32_t ground;

static int plain(const uint8_t *c) { int u = c[0] - 128, v = c[1] - 128; return (u < 0 ? -u : u) + (v < 0 ? -v : v) < 28; }

/* finds the black panels, the luma of the background and whether this is a light map at all */
static int look(const uint8_t *d)
{
    static const uint8_t dx[8] = {1, 5, 3, 7, 1, 5, 3, 7};
    uint32_t count[256], open_cells = 0, points = 0, i, below, best, best_at, middle;
    int cx, cy, k, bright;
    memset(count, 0, sizeof count);
    for (cy = 0; cy < CH; ++cy) for (cx = 0; cx < CW; ++cx) {
        const uint8_t *y = d + ((uint32_t)cy * 8u + 1u) * W + (uint32_t)cx * 8u, *c = d + (H + (uint32_t)cy * 4u + 1u) * W + (uint32_t)cx * 8u;
        uint8_t v[8];
        int dark = 0;
        for (k = 0; k < 8; ++k) { v[k] = y[(uint32_t)(k >> 1) * 2u * W + dx[k]]; dark += v[k] < BLACK; }
        cell[cy][cx] = dark >= 6 && plain(c + 2) && plain(c + 6);
        if (cell[cy][cx]) continue;
        ++open_cells;
        for (k = 0; k < 8; ++k) ++count[v[k]];
        points += 8u;
    }
    if (!points) return 0;
    for (i = 0, below = 0; i < 255u && (below += count[i]) < points / 2u; ++i) { }
    middle = i;
    bright = light == 1 ? open_cells >= CW * CH / 4 && middle > 120u : open_cells >= CW * CH * 2 / 5 && middle > 150u;
    if (!bright) return 0;
    for (i = 142u, best = 0, best_at = 210u; i < 253u; ++i) {
        uint32_t n = count[i - 2u] + count[i - 1u] + count[i] + count[i + 1u] + count[i + 2u];
        if (n > best) { best = n; best_at = i; }
    }
    if (light != 1 || !ground) ground = best_at;
    else if (best_at > ground) ground += best_at - ground > 2u ? 2u : 1u;       /* slowly, so that the brightness does not jump */
    else if (best_at < ground) ground -= ground - best_at > 2u ? 2u : 1u;
    panel_count = 0;
    for (cy = 0; cy < CH; ++cy) for (cx = 0; cx < CW; ++cx) if (cell[cy][cx] == 1) {
        struct panel p = {cx, cy, cx, cy};
        int head = 0, tail = 0, wide, high;
        queue[tail++] = (uint16_t)(cy * CW + cx); cell[cy][cx] = 2;
        while (head < tail) {
            int at = queue[head++], x = at % CW, y = at / CW;
            if (x < p.x0) p.x0 = x;
            if (x > p.x1) p.x1 = x;
            if (y > p.y1) p.y1 = y;
#define NEXT(X, Y) if (cell[Y][X] == 1) { cell[Y][X] = 2; queue[tail++] = (uint16_t)((Y) * CW + (X)); }
            if (x) NEXT(x - 1, y)
            if (x < CW - 1) NEXT(x + 1, y)
            if (y) NEXT(x, y - 1)
            if (y < CH - 1) NEXT(x, y + 1)
        }
        wide = p.x1 - p.x0 + 1; high = p.y1 - p.y0 + 1;
        if (tail >= 24 && wide >= 8 && high >= 3 && tail * 100 >= wide * high * 35 && panel_count < PANELS) panels[panel_count++] = p;
    }
    return 1;
}

/* from where to where a panel reaches in one row of the picture; 0 = not there */
static int reach(const uint8_t *y, const uint8_t *c, const struct panel *p, int *from, int *to)
{
    int a = p->x0 * 8 - 10, b = p->x1 * 8 + 18, x, black = 0;
    if (a < 0) a = 0;
    if (b > (int)W) b = (int)W;
    while (a < b && !(y[a] < BLACK && plain(c + (a & ~1)))) ++a;
    while (b > a && !(y[b - 1] < BLACK && plain(c + ((b - 1) & ~1)))) --b;
    if (b - a < 24) return 0;
    for (x = a; x < b; ++x) black += y[x] < BLACK;
    if (black * 2 < b - a) return 0;
    *from = a; *to = b;
    return 1;
}

static void darken(uint8_t *d)
{
    static int16_t span[PANELS][H][2];      /* what each panel covers in each row; from == to: nothing */
    static uint8_t keep[W * 3u], strong[H / 2u + 2u][W / 2u + 32u], near[W / 2u + 16u];      /* one empty row and column around it */
    struct view_tone t;
    uint32_t y, x;
    int i, k, above;
    t.ground = (uint8_t)ground;
    above = (int)ground < 235 ? 60 * 16 / (235 - (int)ground) : 80;
    t.above = (uint8_t)(above > 80 ? 80 : above);
    t.below = (uint8_t)(200u * 64u / (ground - 16u));
    for (i = 0; i < panel_count; ++i) {
        int top = panels[i].y0 * 8 - 8, end = panels[i].y1 * 8 + 16, first = -1, last = -1, a, b;
        memset(span[i], 0, sizeof span[i]);
        if (top < 0) top = 0;
        if (end > (int)H) end = (int)H;
        for (k = top; k < end; ++k) if (reach(d + (uint32_t)k * W, d + (H + (uint32_t)k / 2u) * W, &panels[i], &a, &b)) {
            span[i][k][0] = (int16_t)a; span[i][k][1] = (int16_t)b;
            if (first < 0) first = k;
            last = k;
        }
        for (k = first + 1; first >= 0 && k < last; ++k) if (span[i][k][0] == span[i][k][1]) { span[i][k][0] = span[i][k - 1][0]; span[i][k][1] = span[i][k - 1][1]; }     /* rows full of letters */
    }
    for (y = 0; y < H / 2u; ++y) rows->vivid(strong[y + 1u] + 16, d + 2u * y * W, d + (H + y) * W);
    for (y = 0; y < H; y += 2u) {
        uint8_t *y0 = d + y * W, *y1 = y0 + W, *c = d + (H + y / 2u) * W;
        int touched = 0;
        for (i = 0; i < panel_count; ++i) touched |= (int)y >= panels[i].y0 * 8 - 12 && (int)y < panels[i].y1 * 8 + 20;
        if (touched) { memcpy(keep, y0, W); memcpy(keep + W, y1, W); memcpy(keep + 2u * W, c, W); }
        rows->spread(near, strong[y / 2u] + 16, strong[y / 2u + 1u] + 16, strong[y / 2u + 2u] + 16);
        rows->tone(y0, y1, c, strong[y / 2u + 1u] + 16, near, &t);
        if (!touched) continue;
        for (i = 0; i < panel_count; ++i) for (k = 0; k < 2; ++k) {
            int row = (int)y + k, a = 0, b = 0, j;
            uint8_t *o = k ? y1 : y0;
            const uint8_t *was = keep + (k ? W : 0u);
            /* the soft edge around a panel would shine: it is kept dark, except where a strong colour touches the panel */
            for (j = row - 4; j <= row + 4; ++j) if (j >= 0 && j < (int)H && span[i][j][0] != span[i][j][1]) {
                if (a == b) { a = span[i][j][0]; b = span[i][j][1]; }
                if (span[i][j][0] < a) a = span[i][j][0];
                if (span[i][j][1] > b) b = span[i][j][1];
            }
            if (a == b) continue;
            for (j = a > 8 ? a - 8 : 0; j < b + 8 && j < (int)W; ++j) if (o[j] > 46u && plain(keep + 2u * W + (j & ~1))) o[j] = 46u;
            a = span[i][row][0]; b = span[i][row][1];
            if (a == b) continue;
            memcpy(o + a, was + a, (size_t)(b - a));
            for (x = (uint32_t)a & ~1u; x < (uint32_t)b; ++x) c[x] = keep[2u * W + x];
        }
    }
}

int view_put(uint8_t *nv12, const struct dcc_i420_source *s, int night)
{
    if (size(nv12, s)) return -1;
    if (s->full) rows->range(nv12, nv12 + W * H, W * H, W * H / 2u);
    light = look(nv12);
    if (light && night) darken(nv12);
    return light;
}

void view_info(uint32_t seen[3])
{
    int i;
    seen[0] = light == 1 ? ground : 0u; seen[1] = seen[2] = 0;
    for (i = 0; light == 1 && i < panel_count; ++i) {
        uint32_t wide = (uint32_t)(panels[i].x1 - panels[i].x0 + 1) * 8u;
        if (wide > seen[1]) { seen[1] = wide; seen[2] = (uint32_t)(panels[i].y1 - panels[i].y0 + 1) * 8u; }
    }
}
