#ifndef AANAV_SHA_H
#define AANAV_SHA_H
#include <stddef.h>
#include <stdint.h>
struct sha { uint32_t h[8]; uint8_t b[64]; uint32_t n; uint64_t total; };
void sha_init(struct sha *); void sha_add(struct sha *, const uint8_t *, size_t); void sha_end(struct sha *, char hex[65]);
#endif
