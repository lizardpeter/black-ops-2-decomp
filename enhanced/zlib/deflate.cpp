// zlib/deflate.cpp, enhanced (P0143): the game compresses with zlib 1.4's deflate instead of 1.2.3's.
//
// Every caller in the exe compresses one buffer in one go with the same settings, so the compiler made three functions
// out of the library's that take only the stream: the settings below are what it built into them. The callers never look
// at the state, so zlib 1.4 allocates its own, through the exe's allocator as before. What comes out is ordinary deflate
// data, which the original game reads too.
#ifdef T6_STORE
extern "C" {
#define Z_PREFIX
#define Z_SOLO
#define NO_GZIP
#include "../../external/zlib-1.4/zlib.h"
#undef deflateInit_
#undef deflate
#undef deflateEnd
}

// zutil.cpp's (Store MP 1404B71F0 and 1404B7240, over malloc and free)
unsigned char *zcalloc(unsigned char *opaque, unsigned int items, unsigned int size);
void zcfree(unsigned char *opaque, unsigned char *address);

// Store MP 1404B1E80, ZM 1404B2A50: deflateInit2 at the fastest level, raw (no header or checksum), with an 8 KB window and the
// least memory
extern "C" int deflateInit_(z_streamp strm)
{
	if (!strm)
		return Z_STREAM_ERROR;
	if (!strm->zalloc) {
		strm->zalloc = reinterpret_cast<alloc_func>(zcalloc);
		strm->opaque = nullptr;
	}
	if (!strm->zfree)
		strm->zfree = reinterpret_cast<free_func>(zcfree);
	return z_deflateInit2_(strm, Z_BEST_SPEED, Z_DEFLATED, -13, 1, Z_DEFAULT_STRATEGY, ZLIB_VERSION, sizeof(z_stream));
}

// Store MP 1404B2250, ZM 1404B2E20: always the whole input
extern "C" int deflate(z_streamp strm)
{
	return z_deflate(strm, Z_FINISH);
}

// Store MP 1404B2530, ZM 1404B3100
extern "C" int deflateEnd(z_streamp strm)
{
	return z_deflateEnd(strm);
}
#endif
