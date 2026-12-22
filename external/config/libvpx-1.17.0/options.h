/* libvpx 1.17.0 for the enhanced build (included ahead of every file of its), this repo's own. The generated headers
   beside this one are what its configure makes of
     --target=x86_64-win64-gcc --as=nasm --disable-vp9 --disable-postproc --disable-avx512
   (VP8, both ways: all the game uses) with HAVE_PTHREAD_H and HAVE_UNISTD_H off, so its threads are Windows'. */
#pragma once

/* the exe's names belong to enhanced/webm/vpx_codec.cpp */
#define vpx_codec_dec_init_ver vpx1170_codec_dec_init_ver
#define vpx_codec_decode vpx1170_codec_decode
#define vpx_codec_get_frame vpx1170_codec_get_frame
#define vpx_codec_destroy vpx1170_codec_destroy
#define vpx_codec_control_ vpx1170_codec_control_
#define vpx_codec_enc_init_ver vpx1170_codec_enc_init_ver
#define vpx_codec_enc_config_default vpx1170_codec_enc_config_default
#define vpx_codec_encode vpx1170_codec_encode
#define vpx_codec_get_cx_data vpx1170_codec_get_cx_data
