#include "tr_encoder.h"
#include <libswscale/swscale.h>
#include <libavutil/time.h>
#include <stdlib.h>
#include <x264.h>

typedef struct {
    x264_t *codec;
    x264_picture_t picture;
    struct SwsContext *scale;
    tr_packet_cb callback;
    void *userdata;
    int width, height;
} software_t;

void tr_x264_destroy(void *ctx) {
    software_t *s = ctx;
    if (s->codec) x264_encoder_close(s->codec);
    sws_freeContext(s->scale);
    x264_picture_clean(&s->picture);
    free(s);
}

void *tr_x264_create(const tr_encoder_cfg_t *cfg, tr_packet_cb cb, void *userdata) {
    if (cfg->codec != TR_CODEC_H264 || !cfg->width || !cfg->height) return NULL;
    x264_param_t p;
    if (x264_param_default_preset(&p, "ultrafast", "zerolatency")) return NULL;
    p.i_width = cfg->width;
    p.i_height = cfg->height;
    p.i_csp = X264_CSP_I420;
    p.i_fps_num = cfg->fps ? cfg->fps : 30;
    p.i_fps_den = 1;
    p.i_timebase_num = 1;
    p.i_timebase_den = 1000000;
    p.i_keyint_max = 2 * p.i_fps_num;
    p.b_repeat_headers = p.b_annexb = 1;
    p.i_log_level = X264_LOG_WARNING;
    p.rc.i_rc_method = X264_RC_ABR;
    p.rc.i_bitrate = cfg->bitrate_bps ? cfg->bitrate_bps / 1000 : 8000;
    p.rc.i_vbv_max_bitrate = p.rc.i_vbv_buffer_size = p.rc.i_bitrate;
    software_t *s = calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->callback = cb;
    s->userdata = userdata;
    s->width = p.i_width;
    s->height = p.i_height;
    if (x264_picture_alloc(&s->picture, p.i_csp, p.i_width, p.i_height)) {
        free(s);
        return NULL;
    }
    s->codec = x264_encoder_open(&p);
    if (!s->codec) {
        tr_x264_destroy(s);
        return NULL;
    }
    return s;
}

int tr_x264_set_bitrate(void *ctx, uint32_t bps) {
    software_t *s = ctx;
    if (bps < 1000) return -1;
    x264_param_t p;
    x264_encoder_parameters(s->codec, &p);
    p.rc.i_bitrate = p.rc.i_vbv_max_bitrate = p.rc.i_vbv_buffer_size = bps / 1000;
    return x264_encoder_reconfig(s->codec, &p);
}

int tr_x264_encode(void *ctx, const tr_frame_t *f, bool idr) {
    software_t *s = ctx;
    if (!f || f->is_dmabuf || !f->shm_data || !f->width || !f->height ||
        f->width > f->stride / 4 || f->stride > INT32_MAX || f->height > f->shm_size / f->stride)
        return -1;
    enum AVPixelFormat format;
    switch (f->drm_format) {
        case 0x34325258: case 0x34325241: format = AV_PIX_FMT_BGRA; break; /* XR24, AR24 */
        case 0x34324258: case 0x34324241: format = AV_PIX_FMT_RGBA; break; /* XB24, AB24 */
        default: return -1;
    }
    int64_t start = av_gettime_relative();
    s->scale = sws_getCachedContext(s->scale, f->width, f->height, format,
                                    s->width, s->height, AV_PIX_FMT_YUV420P,
                                    SWS_FAST_BILINEAR, NULL, NULL, NULL);
    const uint8_t *pixels[] = {f->shm_data, NULL, NULL, NULL};
    int strides[] = {(int)f->stride, 0, 0, 0};
    if (!s->scale || sws_scale(s->scale, pixels, strides, 0, f->height,
                               s->picture.img.plane, s->picture.img.i_stride) != s->height) return -1;
    s->picture.i_pts = f->pts_us;
    s->picture.i_type = idr ? X264_TYPE_IDR : X264_TYPE_AUTO;
    x264_picture_t out;
    x264_nal_t *nals;
    int count;
    int bytes = x264_encoder_encode(s->codec, &nals, &count, &s->picture, &out);
    if (bytes < 0) return -1;
    if (bytes > 0) {
        tr_encoded_pkt_t pkt = {.data=nals[0].p_payload, .size=(size_t)bytes, .pts_us=out.i_pts,
                                .is_keyframe=out.b_keyframe, .encode_ms=(av_gettime_relative()-start)/1000.0};
        s->callback(&pkt, s->userdata);
    }
    return 0;
}
