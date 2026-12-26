#ifndef AANAV_SHA1_H
#define AANAV_SHA1_H
/* SHA-1, only because the firmware's own list of files (hashes.txt) uses it */
#include <stddef.h>
#include <stdint.h>
struct sha1 { uint32_t h[5]; uint8_t b[64]; uint32_t n; uint64_t total; };
#define SHA1_L(x, n) ((x) << (n) | (x) >> (32 - (n)))
static void sha1_block(struct sha1 *s, const uint8_t *p)
{
    uint32_t w[80], a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4], t, i;
    for (i = 0; i < 16; ++i, p += 4) w[i] = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    for (; i < 80; ++i) { t = w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16]; w[i] = SHA1_L(t, 1); }
    for (i = 0; i < 80; ++i) {
        t = i < 20 ? ((b & c) | (~b & d)) + 0x5a827999u : i < 40 ? (b ^ c ^ d) + 0x6ed9eba1u : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdcu : (b ^ c ^ d) + 0xca62c1d6u;
        t += SHA1_L(a, 5) + e + w[i]; e = d; d = c; c = SHA1_L(b, 30); b = a; a = t;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d; s->h[4] += e;
}
static void sha1_init(struct sha1 *s) { s->h[0] = 0x67452301u; s->h[1] = 0xefcdab89u; s->h[2] = 0x98badcfeu; s->h[3] = 0x10325476u; s->h[4] = 0xc3d2e1f0u; s->n = 0; s->total = 0; }
static void sha1_add(struct sha1 *s, const uint8_t *p, size_t n) { s->total += n; while (n--) { s->b[s->n++] = *p++; if (s->n == 64) { sha1_block(s, s->b); s->n = 0; } } }
static void sha1_end(struct sha1 *s, char hex[41])
{
    uint64_t bits = s->total * 8; uint8_t x = 0x80, l[8]; int i;
    sha1_add(s, &x, 1); x = 0; while (s->n != 56) sha1_add(s, &x, 1);
    for (i = 0; i < 8; ++i) l[i] = (uint8_t)(bits >> (56 - 8 * i));
    sha1_add(s, l, 8);
    for (i = 0; i < 40; ++i) hex[i] = "0123456789abcdef"[s->h[i / 8] >> (28 - 4 * (i % 8)) & 15u];
    hex[40] = 0;
}
#endif
