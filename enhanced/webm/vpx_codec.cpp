// The game's movies and its video stream, enhanced (P0141): libvpx 1.17.0 instead of the exe's 1.1.0.
//
// Store plays its .webm movies (VP8) and encodes the PC's video stream through these nine functions of the library, and
// never looks inside a codec. So the nine are replaced together: a codec one of them opens is only ever seen by the
// others. The structures the game fills and reads (settings, pictures, packets) stay 1.1.0's; external/config/
// libvpx-1.17.0/vpx_t6.c translates them. VP8 is decoded exactly, so the movies' pictures are the same.
#ifdef T6_STORE
#include <stddef.h>

struct vpx_codec_ctx;        // 0x38 bytes, the caller's
struct vpx_codec_iface;      // the exe's tables of its own codecs: only what they can do is read
struct vpx_codec_dec_cfg;    // threads, width, height
struct vpx_codec_enc_cfg;    // 1.1.0's, 0xF8 bytes
struct vpx_image;            // 1.1.0's, 0x70 bytes
struct vpx_codec_cx_pkt;

extern "C" {

// vpx_t6.c, on the current library
int t6_vpx_dec_init(vpx_codec_ctx *ctx, const vpx_codec_iface *iface, const vpx_codec_dec_cfg *cfg, long flags, int version);
int t6_vpx_decode(vpx_codec_ctx *ctx, const unsigned char *data, unsigned int size, void *user, long deadline);
const vpx_image *t6_vpx_get_frame(vpx_codec_ctx *ctx, const void **iter);
int t6_vpx_destroy(vpx_codec_ctx *ctx);
int t6_vpx_control(vpx_codec_ctx *ctx, int id, int value);
int t6_vpx_enc_config_default(const vpx_codec_iface *iface, vpx_codec_enc_cfg *cfg, unsigned int usage);
int t6_vpx_enc_init(vpx_codec_ctx *ctx, const vpx_codec_iface *iface, const vpx_codec_enc_cfg *cfg, long flags, int version);
int t6_vpx_encode(vpx_codec_ctx *ctx, const vpx_image *image, long long pts, unsigned long duration, long flags,
	unsigned long deadline);
const vpx_codec_cx_pkt *t6_vpx_get_cx_data(vpx_codec_ctx *ctx, const void **iter);

// Store MP 140003DF0, ZM 140003DF0
int vpx_codec_dec_init_ver(vpx_codec_ctx *ctx, const vpx_codec_iface *iface, const vpx_codec_dec_cfg *cfg, long flags,
	int version)
{
	return t6_vpx_dec_init(ctx, iface, cfg, flags, version);
}

// Store MP 140003F40, ZM 140003F40
int vpx_codec_decode(vpx_codec_ctx *ctx, const unsigned char *data, unsigned int size, void *user, long deadline)
{
	return t6_vpx_decode(ctx, data, size, user, deadline);
}

// Store MP 140003FA0, ZM 140003FA0. The picture is the decoder's until its next call.
const vpx_image *vpx_codec_get_frame(vpx_codec_ctx *ctx, const void **iter)
{
	return t6_vpx_get_frame(ctx, iter);
}

// Store MP 140004BB0, ZM 140004BB0
int vpx_codec_destroy(vpx_codec_ctx *ctx)
{
	return t6_vpx_destroy(ctx);
}

// Store MP 140004C10, ZM 140004C10. Variadic in the library; the game only ever passes one number.
int vpx_codec_control_(vpx_codec_ctx *ctx, int id, int value)
{
	return t6_vpx_control(ctx, id, value);
}

// Store MP 140004CA0, ZM 140004CA0
int vpx_codec_enc_init_ver(vpx_codec_ctx *ctx, const vpx_codec_iface *iface, const vpx_codec_enc_cfg *cfg, long flags,
	int version)
{
	return t6_vpx_enc_init(ctx, iface, cfg, flags, version);
}

// Store MP 140004DB0, ZM 140004DB0
int vpx_codec_enc_config_default(const vpx_codec_iface *iface, vpx_codec_enc_cfg *cfg, unsigned int usage)
{
	return t6_vpx_enc_config_default(iface, cfg, usage);
}

// Store MP 140004E40, ZM 140004E40
int vpx_codec_encode(vpx_codec_ctx *ctx, const vpx_image *image, long long pts, unsigned long duration, long flags,
	unsigned long deadline)
{
	return t6_vpx_encode(ctx, image, pts, duration, flags, deadline);
}

// Store MP 140004FE0, ZM 140004FE0
const vpx_codec_cx_pkt *vpx_codec_get_cx_data(vpx_codec_ctx *ctx, const void **iter)
{
	return t6_vpx_get_cx_data(ctx, iter);
}

}
#endif
