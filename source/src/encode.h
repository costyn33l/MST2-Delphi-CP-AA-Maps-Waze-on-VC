#ifndef AANAV_ENCODE_H
#define AANAV_ENCODE_H
#include <stdint.h>
/* The function of the NavigationServer that hands one finished map picture to the encoder: VE_Encode(ctx, req, rsp, timeout). The program
 * has no symbols, so the function is recognised by its code. It is the same, word for word, in P0867D, P0879D, P0883D and P0891D; only the place differs (P0883D: as in P0879D).
 * The first eight words are compared one by one, all words up to the constants behind the code by a checksum. In the checksum the target
 * of a call is left out, because it depends on where the function lies. */
#define ENCODE_P0879D 0x00252758u
#define ENCODE_P0867D 0x00252308u
#define ENCODE_P0891D 0x00252460u
#define ENCODE_WORDS 223u
#define ENCODE_SUM 0xe3896a17u
#define NAV_BASE 0x00100000u    /* where the program is loaded; the installer checks it */
static const uint32_t encode_head[8] = {0xe92d4010u, 0xe24dd030u, 0xe59f436cu, 0xe08f4004u, 0xe58d0014u, 0xe58d1010u, 0xe58d200cu, 0xe58d3008u};
/* the end of the program's code from the first 109 words of the file (or of the memory at NAV_BASE); 0 = not a program loaded from its first byte at NAV_BASE */
#define ENCODE_HEAD 109u
static inline uint32_t encode_text(const uint32_t *h)
{
    unsigned i, n = h[11] & 0xffffu;
    if (h[0] != 0x464c457fu || h[7] != 52u || h[10] != 0x200034u || n > 12u) return 0;
    for (i = 0; i < n; ++i) { const uint32_t *p = h + 13 + 8 * i; if (p[0] == 1u && (p[6] & 1u) && !p[1] && p[2] == NAV_BASE) return p[4]; }
    return 0;
}
static inline int encode_is(const uint32_t *w)
{
    uint32_t x = 0x811c9dc5u, v;
    unsigned i;
    for (i = 0; i < 8u; ++i) if (w[i] != encode_head[i]) return 0;
    for (i = 0; i < ENCODE_WORDS; ++i) { v = w[i]; if ((v >> 24 & 15u) == 11u) v &= 0xff000000u; x = (x ^ v) * 0x01000193u; }
    return x == ENCODE_SUM;
}
#endif
