#ifndef AANAV_DEC_H
#define AANAV_DEC_H
#include <stddef.h>
#include <stdint.h>
#include "dcc_nv12.h"
int dec_open(int neon);
void dec_flush(void);
int dec_decode(const uint8_t *au, size_t length, struct dcc_i420_source *out); /* 1 picture, 0 none yet, <0 error */
#endif
