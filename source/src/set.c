/* The user's settings: one small file of key=value lines, changed from the green menu or from the card. The projection configuration
 * that tetesh's capture libraries read is always written out from these values, never edited. */
#include "q.h"
#include "aanav.h"
#include "set.h"

static const struct settings defaults = {5000, 1, 0, 0, 0, 1, 134, 0, 0, 0};
/* An iPhone draws 2 pixels per point, which is 320 dpi in Android's words. Reduced from a larger picture that becomes 320 * 800 / width.
 * 1840x1104 is the largest one of this shape that H.264 allows up to level 4.1 (8192 macroblocks). */
const struct view_size view_sizes[VIEW_SIZES] = {{1840, 1104, 15}, {1600, 960, 20}, {1280, 768, 20}, {1160, 696, 20}, {1070, 642, 25},
                                                  {980, 588, 25}, {910, 546, 25}, {850, 510, 25}, {800, 480, 25}};
static const struct { const char *key; size_t at; int low, high; const char *words[10]; } keys[] = {
    {"limit", offsetof(struct settings, limit), 1500, 12000, {0}},
    {"navignore", offsetof(struct settings, navignore), 0, 1, {"off", "on", 0}},
    {"scene", offsetof(struct settings, scene), 0, 2, {"app", "map", "old", 0}},
    {"layout", offsetof(struct settings, layout), 0, 3, {"top", "left", "right", "auto", 0}},
    {"speed", offsetof(struct settings, speed), 0, 1, {"off", "on", 0}},
    {"card", offsetof(struct settings, card), 0, 1, {"off", "on", 0}},
    {"dpi", offsetof(struct settings, dpi), 80, 320, {0}},
    {"margin", offsetof(struct settings, margin), 0, 2, {"normal", "small", "none", 0}},
    {"theme", offsetof(struct settings, theme), 0, 1, {"night", "app", 0}},
    {"cpdpi", offsetof(struct settings, cpdpi), 0, VIEW_SIZES - 1, {"139", "160", "200", "220", "240", "260", "280", "300", "320", 0}}};
#define KEYS (sizeof keys / sizeof *keys)
#define VALUE(s, i) (*(int *)(void *)((char *)(s) + keys[i].at))

int set_change(struct settings *s, const char *key, const char *value)
{
    unsigned i, k;
    int n = 0;
    for (i = 0; i < KEYS; ++i) if (!strcmp(key, keys[i].key)) break;
    if (i == KEYS) return -1;
    if (keys[i].words[0]) {
        for (k = 0; k < 10u && keys[i].words[k]; ++k) if (!strcmp(value, keys[i].words[k])) { VALUE(s, i) = (int)k; return 0; }
        return -1;
    }
    if (!*value || strlen(value) > 5u) return -1;
    for (; *value; ++value) { if (*value < '0' || *value > '9') return -1; n = n * 10 + (*value - '0'); }
    if ((n < keys[i].low || n > keys[i].high) && !(i == 0 && n == 0)) return -1;
    VALUE(s, i) = n;
    return 0;
}

const char *set_name(const struct settings *s, const char *key)
{
    static char number[4][12];
    static unsigned turn;
    unsigned i;
    for (i = 0; i < KEYS; ++i) if (!strcmp(key, keys[i].key)) {
        if (keys[i].words[0]) return keys[i].words[VALUE(s, i)];
        turn = (turn + 1u) & 3u;
        snprintf(number[turn], sizeof number[0], "%d", VALUE(s, i));
        return number[turn];
    }
    return "?";
}

const char *set_label(const struct settings *s, const char *key)
{
    static const struct { const char *key, *label[9]; } labels[] = {
        {"scene", {"map and directions", "map only", "compatibility"}}, {"layout", {"top", "left", "right", "automatic"}},
        {"speed", {"hidden", "shown"}}, {"card", {"hidden", "shown"}}, {"margin", {"normal", "small", "none"}}, {"theme", {"always night", "chosen by the app"}},
        {"cpdpi", {"139 dpi, like Android Auto", "160 dpi", "200 dpi", "220 dpi", "240 dpi", "260 dpi", "280 dpi", "300 dpi", "320 dpi, iPhone default"}}};
    unsigned i, k;
    for (i = 0; i < sizeof labels / sizeof *labels; ++i) if (!strcmp(key, labels[i].key)) for (k = 0; k < KEYS; ++k) if (!strcmp(key, keys[k].key)) return labels[i].label[VALUE(s, k)];
    return !strcmp(key, "limit") && !s->limit ? "unlimited" : set_name(s, key);
}

void set_load(struct settings *s)
{
    char t[512], *line = t, *next, *eq;
    int f, n;
    *s = defaults;
    if ((f = open(AANAV_SET, O_RDONLY)) < 0) return;
    n = read(f, t, sizeof t - 1u);
    close(f);
    if (n <= 0) return;
    t[n] = 0;
    for (; line; line = next) {
        for (next = line; *next && *next != '\n'; ++next) {}
        if (*next) *next++ = 0; else next = 0;
        for (eq = line; *eq && *eq != '='; ++eq) {}
        if (!*eq) continue;
        *eq++ = 0;
        (void)set_change(s, line, eq);
    }
}

int set_text(const struct settings *s, char *t, size_t size)
{
    size_t at = 0;
    unsigned i;
    for (i = 0; i < KEYS; ++i) {
        int n = snprintf(t + at, size - at, "%s=%s\n", keys[i].key, set_name(s, keys[i].key));
        if (n < 0 || (size_t)n >= size - at) return -1;
        at += (size_t)n;
    }
    return (int)at;
}

int set_projection(const struct settings *s, char *t, size_t size)
{
    static const char *const scenes[] = {"app-ui", "map-only", "map-only-legacy"}, *const layouts[] = {"topAligned", "leftAligned", "rightAligned", "auto"};
    static const int margins[3][4] = {{127, 127, 52, 82}, {60, 60, 26, 40}, {0, 0, 0, 0}};
    const int *m = margins[s->margin];
    int old = s->scene == 2;    /* the older map request allows neither a position nor the speed limit */
    int n = snprintf(t, size,
        "active_video_profile=aid-12\n\n"
        "[android-auto.aid-10]\nhide_app_turn_card=true\ndpi=130\nsafe_area_left=222\nsafe_area_right=222\nsafe_area_top=0\nsafe_area_bottom=0\nshow_street_name=true\n\n"
        "[android-auto.aid-12]\nhide_app_turn_card=%s\ndpi=%d\nsafe_area_left=%d\nsafe_area_right=%d\nsafe_area_top=%d\nsafe_area_bottom=%d\nshow_street_name=true\n\n"
        "[carplay.aid-10]\nscene=map-only\nmaneuver_layout=topAligned\nshow_speed_limit=false\nsafe_area_left=0\nsafe_area_right=0\nsafe_area_top=38\nsafe_area_bottom=40\nshow_street_name=true\n\n"
        "[carplay.aid-12]\nscene=%s\nmaneuver_layout=%s\nshow_speed_limit=%s\nsafe_area_left=%d\nsafe_area_right=%d\nsafe_area_top=%d\nsafe_area_bottom=%d\nshow_street_name=true\n",
        s->card ? "false" : "true", s->dpi, m[0], m[1], m[2], m[3],
        scenes[s->scene], layouts[old ? 3 : s->layout], !old && s->speed ? "true" : "false", m[0], m[1], m[2], m[3]);
    return n < 0 || (size_t)n >= size || n >= 1536 ? -1 : n;
}
