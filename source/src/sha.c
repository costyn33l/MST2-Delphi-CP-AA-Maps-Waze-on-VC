#include "sha.h"
static const uint32_t K[64] = {
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
#define R(x,n) ((x) >> (n) | (x) << (32 - (n)))
static void block(struct sha *s, const uint8_t *p)
{
    uint32_t w[64], v[8], i, a, b;
    for (i = 0; i < 16; ++i, p += 4) w[i] = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    for (; i < 64; ++i) w[i] = w[i-16] + w[i-7] + (R(w[i-15],7) ^ R(w[i-15],18) ^ w[i-15] >> 3) + (R(w[i-2],17) ^ R(w[i-2],19) ^ w[i-2] >> 10);
    for (i = 0; i < 8; ++i) v[i] = s->h[i];
    for (i = 0; i < 64; ++i) {
        a = v[7] + (R(v[4],6) ^ R(v[4],11) ^ R(v[4],25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        b = (R(v[0],2) ^ R(v[0],13) ^ R(v[0],22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        v[7] = v[6]; v[6] = v[5]; v[5] = v[4]; v[4] = v[3] + a; v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; v[0] = a + b;
    }
    for (i = 0; i < 8; ++i) s->h[i] += v[i];
}
void sha_init(struct sha *s)
{
    static const uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    int i; for (i = 0; i < 8; ++i) s->h[i] = h[i];
    s->n = 0; s->total = 0;
}
void sha_add(struct sha *s, const uint8_t *p, size_t n) { s->total += n; while (n--) { s->b[s->n++] = *p++; if (s->n == 64) { block(s, s->b); s->n = 0; } } }
void sha_end(struct sha *s, char hex[65])
{
    uint64_t bits = s->total * 8; uint8_t x = 0x80, l[8]; int i;
    sha_add(s, &x, 1); x = 0; while (s->n != 56) sha_add(s, &x, 1);
    for (i = 0; i < 8; ++i) l[i] = (uint8_t)(bits >> (56 - 8 * i));
    sha_add(s, l, 8);
    for (i = 0; i < 64; ++i) hex[i] = "0123456789abcdef"[s->h[i / 8] >> (28 - 4 * (i % 8)) & 15u];
    hex[64] = 0;
}
