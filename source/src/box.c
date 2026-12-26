/* A flight recorder for the CarPlay map: the last half minute of numbers, one line a second, stays in memory. When the map is gone although
 * nobody asked for that, these lines and the ones of the next seconds are written to the unit's storage in one go. */
#include "keep.h"
#include "box.h"
#define LINES 44u
#define WIDTH 112u
static char line[LINES][WIDTH], out[LINES * WIDTH + 200u];
static unsigned at, have, after, events;
static const char *why;
static uint32_t why_value, refill;

void box_flush(void)
{
    unsigned i, n;
    int k;
    if (!why) return;
    k = keep_date(out, 40);
    n = k > 0 ? (unsigned)k : 0u;
    k = snprintf(out + n, sizeof out - n, "==== %s %u ====\n", why, (unsigned)why_value);
    if (k > 0) n += (unsigned)k;
    for (i = 0; i < have; ++i) {
        const char *t = line[(at + LINES - have + i) % LINES];
        unsigned l = (unsigned)strlen(t);
        if (n + l + 1u > sizeof out) break;
        memcpy(out + n, t, l);
        n += l;
    }
    why = 0; have = 0;
    keep_text(out, n, 1);
}

void box_second(const char *text)
{
    (void)snprintf(line[at], WIDTH, "%s", text);
    line[at][WIDTH - 2u] = line[at][WIDTH - 2u] ? '\n' : 0;     /* a line that was cut still ends */
    at = (at + 1u) % LINES;
    if (have < LINES) ++have;
    if (why && !--after) box_flush();
}

void box_event(const char *what, uint32_t value, int usual)
{
    uint32_t now = q_ms();
    if (now - refill > 900000u) { refill = now; events = events > 4u ? events - 4u : 0u; }
    if (why || events >= (usual ? 6u : 14u)) return;
    ++events; why = what; why_value = value; after = 12u;
}
