/* H.264 decoding with FFmpeg 6.1.5 (LGPL-2.1-or-later, decoder h264 only; changed only in ffpatch/arm-aligned.patch). */
#include <libavcodec/avcodec.h>
#include <libavutil/cpu.h>
#include <libavutil/log.h>
#include "dec.h"
static AVCodecContext *ctx;
static AVFrame *frame;
static AVPacket *packet;
static uint8_t *buffer;
static size_t capacity;
static void quiet(void *a, int b, const char *c, va_list d) { (void)a; (void)b; (void)c; (void)d; }
/* FFmpeg would look the processor up in /proc/self/auxv, which this system does not have; the caller knows */
int ff_get_cpu_flags_arm(void);
size_t ff_get_cpu_max_align_arm(void);
int ff_get_cpu_flags_arm(void) { return 0; }
size_t ff_get_cpu_max_align_arm(void) { return 16; }
int dec_open(int neon)
{
    const AVCodec *codec;
    if (ctx) return 0;
    av_force_cpu_flags(neon ? AV_CPU_FLAG_ARMV5TE | AV_CPU_FLAG_ARMV6 | AV_CPU_FLAG_ARMV6T2 | AV_CPU_FLAG_VFP | AV_CPU_FLAG_VFPV3 | AV_CPU_FLAG_NEON : 0);
    av_log_set_level(AV_LOG_QUIET);
    av_log_set_callback(quiet);
    codec = avcodec_find_decoder(AV_CODEC_ID_H264);
    if (!codec || !(ctx = avcodec_alloc_context3(codec))) return -1;
    ctx->flags |= AV_CODEC_FLAG_LOW_DELAY;
    ctx->thread_count = 1;
    if (avcodec_open2(ctx, codec, NULL) < 0) return -2;
    frame = av_frame_alloc();
    packet = av_packet_alloc();
    return frame && packet ? 0 : -3;
}
void dec_flush(void) { if (ctx) avcodec_flush_buffers(ctx); }
int dec_decode(const uint8_t *au, size_t length, struct dcc_i420_source *out)
{
    int rc;
    if (!ctx || !length || length > 4u << 20) return -1;
    if (capacity < length + AV_INPUT_BUFFER_PADDING_SIZE) {
        size_t want = length + length / 2 + AV_INPUT_BUFFER_PADDING_SIZE;
        uint8_t *next = av_realloc(buffer, want);
        if (!next) return -2;
        buffer = next; capacity = want;
    }
    memcpy(buffer, au, length);
    memset(buffer + length, 0, AV_INPUT_BUFFER_PADDING_SIZE);
    packet->data = buffer; packet->size = (int)length;
    if (avcodec_send_packet(ctx, packet) < 0) return -3;
    rc = avcodec_receive_frame(ctx, frame);
    if (rc == AVERROR(EAGAIN)) return 0;
    if (rc < 0) return -4;
    if (frame->format != AV_PIX_FMT_YUV420P && frame->format != AV_PIX_FMT_YUVJ420P) return -5;
    out->y = frame->data[0]; out->u = frame->data[1]; out->v = frame->data[2];
    out->y_stride = (uint32_t)frame->linesize[0]; out->u_stride = (uint32_t)frame->linesize[1]; out->v_stride = (uint32_t)frame->linesize[2];
    out->full = frame->format == AV_PIX_FMT_YUVJ420P || frame->color_range == AVCOL_RANGE_JPEG;
    out->width = (uint32_t)frame->width; out->height = (uint32_t)frame->height;
    return 1;
}
