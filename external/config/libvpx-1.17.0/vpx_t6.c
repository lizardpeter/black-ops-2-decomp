/* The game's calls into libvpx (enhanced/webm/vpx_codec.cpp), which it makes with 1.1.0's structures, answered by
   1.17.0. This repo's own. The game never looks inside a codec: its context only holds what is here. */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "vpx/vp8cx.h"
#include "vpx/vp8dx.h"
#include "vpx/vpx_decoder.h"
#include "vpx/vpx_encoder.h"

/* 1.1.0's vpx_image_t */
typedef struct {
    int fmt;
    unsigned w, h, d_w, d_h, x_chroma_shift, y_chroma_shift;
    unsigned char *planes[4];
    int stride[4], bps;
    void *user_priv;
    unsigned char *img_data;
    int img_data_owner, self_allocd;
} OldImage;
_Static_assert(sizeof(OldImage) == 0x70 && offsetof(OldImage, planes) == 0x20 && offsetof(OldImage, stride) == 0x40, "1.1.0");

/* 1.1.0's vpx_codec_enc_cfg_t */
typedef struct {
    unsigned g_usage, g_threads, g_profile, g_w, g_h;
    vpx_rational_t g_timebase;
    unsigned g_error_resilient, g_pass, g_lag_in_frames;
    unsigned rc_dropframe_thresh, rc_resize_allowed, rc_resize_up_thresh, rc_resize_down_thresh, rc_end_usage;
    vpx_fixed_buf_t rc_twopass_stats_in;
    unsigned rc_target_bitrate, rc_min_quantizer, rc_max_quantizer, rc_undershoot_pct, rc_overshoot_pct;
    unsigned rc_buf_sz, rc_buf_initial_sz, rc_buf_optimal_sz;
    unsigned rc_2pass_vbr_bias_pct, rc_2pass_vbr_minsection_pct, rc_2pass_vbr_maxsection_pct;
    unsigned kf_mode, kf_min_dist, kf_max_dist;
    unsigned ts_number_layers, ts_target_bitrate[5], ts_rate_decimator[5], ts_periodicity, ts_layer_id[16];
} OldConfig;
_Static_assert(sizeof(OldConfig) == 0xF8 && offsetof(OldConfig, rc_twopass_stats_in) == 0x40 &&
               offsetof(OldConfig, kf_max_dist) == 0x84, "1.1.0");

/* 1.1.0's vpx_codec_iface_t, the exe's own tables, as far as telling a decoder from an encoder takes */
typedef struct {
    const char *name;
    int abi;
    int caps;
} OldInterface;

/* what the game's context points to: 1.17.0's context, and the last picture as the game reads it */
typedef struct {
    vpx_codec_ctx_t codec;
    OldImage image;
} Codec;

/* 1.1.0's vpx_codec_ctx_t */
typedef struct {
    const char *name;
    const OldInterface *iface;
    int err;
    const char *err_detail;
    unsigned long init_flags;
    const void *config;
    Codec *priv;
} OldContext;
_Static_assert(sizeof(OldContext) == 0x38 && offsetof(OldContext, priv) == 0x30, "1.1.0");

/* a packet is still where 1.1.0 put it: the game reads the kind, data, size, times and flags */
_Static_assert(sizeof(vpx_codec_cx_pkt_t) == 0x88 && offsetof(vpx_codec_cx_pkt_t, data.frame.sz) == 0x10 &&
               offsetof(vpx_codec_cx_pkt_t, data.frame.pts) == 0x18 && offsetof(vpx_codec_cx_pkt_t, data.frame.flags) == 0x24, "packet");

static int fail(OldContext *ctx, int error)
{
    if (ctx)
        ctx->err = error;
    return error;
}

static int done(OldContext *ctx, vpx_codec_err_t error)
{
    ctx->err = error;
    ctx->err_detail = ctx->priv ? ctx->priv->codec.err_detail : 0;
    return error;
}

static int check_interface(const OldInterface *iface, int capability)
{
    if (!iface)
        return VPX_CODEC_INVALID_PARAM;
    if (iface->abi != 4)
        return VPX_CODEC_ABI_MISMATCH;
    return iface->caps & capability ? VPX_CODEC_OK : VPX_CODEC_INCAPABLE;
}

static Codec *open_codec(OldContext *ctx, const OldInterface *iface, unsigned long flags)
{
    memset(ctx, 0, sizeof *ctx);
    Codec *codec = calloc(1, sizeof *codec);
    if (codec) {
        ctx->name = iface->name;
        ctx->iface = iface;
        ctx->init_flags = flags;
        ctx->priv = codec;
    }
    return codec;
}

static int opened(OldContext *ctx, vpx_codec_err_t error)
{
    if (error) {  /* the library has already let go of its own */
        free(ctx->priv);
        memset(ctx, 0, sizeof *ctx);
    }
    return fail(ctx, error);
}

int t6_vpx_dec_init(OldContext *ctx, const OldInterface *iface, const vpx_codec_dec_cfg_t *cfg, long flags, int version)
{
    const int error = version != 5 ? VPX_CODEC_ABI_MISMATCH : !ctx ? VPX_CODEC_INVALID_PARAM : check_interface(iface, VPX_CODEC_CAP_DECODER);
    if (error)
        return fail(ctx, error);
    Codec *codec = open_codec(ctx, iface, flags);
    if (!codec)
        return fail(ctx, VPX_CODEC_MEM_ERROR);
    return opened(ctx, vpx_codec_dec_init(&codec->codec, vpx_codec_vp8_dx(), cfg, flags));
}

int t6_vpx_decode(OldContext *ctx, const unsigned char *data, unsigned size, void *user, long deadline)
{
    if (!ctx || !ctx->priv)
        return fail(ctx, ctx ? VPX_CODEC_ERROR : VPX_CODEC_INVALID_PARAM);
    return done(ctx, vpx_codec_decode(&ctx->priv->codec, data, size, user, deadline));
}

const OldImage *t6_vpx_get_frame(OldContext *ctx, vpx_codec_iter_t *iter)
{
    if (!ctx || !iter || !ctx->priv)
        return 0;
    const vpx_image_t *in = vpx_codec_get_frame(&ctx->priv->codec, iter);
    if (!in)
        return 0;
    OldImage *out = &ctx->priv->image;
    memset(out, 0, sizeof *out);
    out->fmt = in->fmt;
    out->w = in->w;
    out->h = in->h;
    out->d_w = in->d_w;
    out->d_h = in->d_h;
    out->x_chroma_shift = in->x_chroma_shift;
    out->y_chroma_shift = in->y_chroma_shift;
    for (int i = 0; i < 4; i++) {
        out->planes[i] = in->planes[i];
        out->stride[i] = in->stride[i];
    }
    out->bps = in->bps;
    out->user_priv = in->user_priv;
    out->img_data = in->img_data;
    return out;
}

int t6_vpx_destroy(OldContext *ctx)
{
    if (!ctx || !ctx->iface || !ctx->priv)
        return fail(ctx, ctx ? VPX_CODEC_ERROR : VPX_CODEC_INVALID_PARAM);
    Codec *codec = ctx->priv;
    vpx_codec_destroy(&codec->codec);
    free(codec);
    ctx->name = 0;
    ctx->iface = 0;
    ctx->priv = 0;
    return fail(ctx, VPX_CODEC_OK);
}

int t6_vpx_control(OldContext *ctx, int id, int value)
{
    if (!ctx || !id)
        return fail(ctx, VPX_CODEC_INVALID_PARAM);
    if (!ctx->priv)
        return fail(ctx, VPX_CODEC_ERROR);
    switch (id) {  /* the encoder settings that are one number; the ids are the same in both versions */
    case VP8E_SET_CPUUSED:
    case VP8E_SET_ENABLEAUTOALTREF:
    case VP8E_SET_NOISE_SENSITIVITY:
    case VP8E_SET_SHARPNESS:
    case VP8E_SET_STATIC_THRESHOLD:
    case VP8E_SET_TOKEN_PARTITIONS:
    case VP8E_SET_ARNR_MAXFRAMES:
    case VP8E_SET_ARNR_STRENGTH:
    case VP8E_SET_ARNR_TYPE:
    case VP8E_SET_TUNING:
    case VP8E_SET_CQ_LEVEL:
    case VP8E_SET_MAX_INTRA_BITRATE_PCT:
        return done(ctx, vpx_codec_control_(&ctx->priv->codec, id, value));
    }
    return fail(ctx, VPX_CODEC_ERROR);
}

#define SAME_SETTINGS(X)                                                                                           \
    X(g_usage) X(g_threads) X(g_profile) X(g_w) X(g_h) X(g_timebase) X(g_error_resilient) X(g_pass)                \
    X(g_lag_in_frames) X(rc_dropframe_thresh) X(rc_resize_allowed) X(rc_resize_up_thresh)                          \
    X(rc_resize_down_thresh) X(rc_end_usage) X(rc_twopass_stats_in) X(rc_target_bitrate) X(rc_min_quantizer)       \
    X(rc_max_quantizer) X(rc_undershoot_pct) X(rc_overshoot_pct) X(rc_buf_sz) X(rc_buf_initial_sz)                 \
    X(rc_buf_optimal_sz) X(rc_2pass_vbr_bias_pct) X(rc_2pass_vbr_minsection_pct) X(rc_2pass_vbr_maxsection_pct)    \
    X(kf_mode) X(kf_min_dist) X(kf_max_dist) X(ts_number_layers) X(ts_periodicity)
#define SAME_LISTS(X) X(ts_target_bitrate) X(ts_rate_decimator) X(ts_layer_id)

int t6_vpx_enc_config_default(const OldInterface *iface, OldConfig *cfg, unsigned usage)
{
    vpx_codec_enc_cfg_t now;
    int error = !cfg ? VPX_CODEC_INVALID_PARAM : check_interface(iface, VPX_CODEC_CAP_ENCODER);
    if (!error)
        error = vpx_codec_enc_config_default(vpx_codec_vp8_cx(), &now, usage);
    if (error)
        return error;
    memset(cfg, 0, sizeof *cfg);
#define X(name) cfg->name = now.name;
    SAME_SETTINGS(X)
#undef X
#define X(name) memcpy(cfg->name, now.name, sizeof cfg->name);
    SAME_LISTS(X)
#undef X
    return VPX_CODEC_OK;
}

int t6_vpx_enc_init(OldContext *ctx, const OldInterface *iface, const OldConfig *cfg, long flags, int version)
{
    vpx_codec_enc_cfg_t now;
    int error = version != 6 ? VPX_CODEC_ABI_MISMATCH : !ctx || !cfg ? VPX_CODEC_INVALID_PARAM
                                                      : check_interface(iface, VPX_CODEC_CAP_ENCODER);
    if (!error)
        error = vpx_codec_enc_config_default(vpx_codec_vp8_cx(), &now, 0);
    if (error)
        return fail(ctx, error);
#define X(name) now.name = cfg->name;
    SAME_SETTINGS(X)
#undef X
#define X(name) memcpy(now.name, cfg->name, sizeof cfg->name);
    SAME_LISTS(X)
#undef X
    /* 1.1.0 took up to 1000 percent, and so may the game's settings; 1.17.0 refuses more than 100 */
    if (now.rc_undershoot_pct > 100 && now.rc_undershoot_pct <= 1000)
        now.rc_undershoot_pct = 100;
    if (now.rc_overshoot_pct > 100 && now.rc_overshoot_pct <= 1000)
        now.rc_overshoot_pct = 100;
    Codec *codec = open_codec(ctx, iface, flags);
    if (!codec)
        return fail(ctx, VPX_CODEC_MEM_ERROR);
    return opened(ctx, vpx_codec_enc_init(&codec->codec, vpx_codec_vp8_cx(), &now, flags));
}

int t6_vpx_encode(OldContext *ctx, const OldImage *in, vpx_codec_pts_t pts, unsigned long duration, long flags, unsigned long deadline)
{
    if (!ctx || !ctx->priv)
        return fail(ctx, ctx ? VPX_CODEC_ERROR : VPX_CODEC_INVALID_PARAM);
    vpx_image_t image;
    if (in) {
        memset(&image, 0, sizeof image);
        switch (in->fmt) {  /* 1.1.0 had each twice, and encoded both the same */
        case 0x102: case 0x104: image.fmt = VPX_IMG_FMT_I420; break;
        case 0x301: case 0x303: image.fmt = VPX_IMG_FMT_YV12; break;
        default: return fail(ctx, VPX_CODEC_INVALID_PARAM);
        }
        image.bit_depth = 8;
        image.w = in->w;
        image.h = in->h;
        image.d_w = in->d_w;
        image.d_h = in->d_h;
        image.x_chroma_shift = in->x_chroma_shift;
        image.y_chroma_shift = in->y_chroma_shift;
        for (int i = 0; i < 4; i++) {
            image.planes[i] = in->planes[i];
            image.stride[i] = in->stride[i];
        }
        image.bps = in->bps;
    }
    return done(ctx, vpx_codec_encode(&ctx->priv->codec, in ? &image : 0, pts, duration, flags, deadline));
}

const vpx_codec_cx_pkt_t *t6_vpx_get_cx_data(OldContext *ctx, vpx_codec_iter_t *iter)
{
    return ctx && ctx->priv && iter ? vpx_codec_get_cx_data(&ctx->priv->codec, iter) : 0;
}
