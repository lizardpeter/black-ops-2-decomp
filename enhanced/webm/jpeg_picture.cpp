// Pictures downloaded for the menus, enhanced (P0142): libjpeg-turbo 3.2.2 instead of the exe's stb_image 1.x.
//
// Url_Load_Work (enhanced/webm/url_load.cpp) hands a downloaded JPEG to this function and shows the brightness and color
// planes it gives back. stb_image's first versions trust the file in many places that later ones check, and don't read
// progressive JPEGs, which many sites send.
#define T6_SOURCE "stb_image/stb_image.cpp"
#ifdef T6_STORE
#include "t6_static.h"

struct stbi_jpeg {  // 0x3798 bytes, set up by the caller; only where the file is matters here
	unsigned char unknown0[0xA0];
	unsigned char *img_buffer;
	unsigned char *img_buffer_end;
};
static_assert(__builtin_offsetof(stbi_jpeg, img_buffer) == 0xA0, "Store stbi_jpeg");

T6_GLOBAL T6_THREAD void *stbi_memglob;    // TLS +0x98 (names made up): stbi_set_memglob's pool, used, size
T6_GLOBAL T6_THREAD int stbi_memglobUsed;  // TLS +0xA0
T6_GLOBAL T6_THREAD int stbi_memglobSize;  // TLS +0xA4

// external/config/libjpeg-turbo-3.2.2/t6_jpeg.c
extern "C" int t6_jpeg_planes(const unsigned char *data, unsigned int length, unsigned char *out, unsigned int room,
	int size[4]);

// Store MP 1405FC0C0, ZM 1405FBFC0: the planes one after the other in the pool; null when the file can't be read
unsigned char *load_jpeg_image_yuv(stbi_jpeg *j, int *width, int *height, int *uvWidth, int *uvHeight)
{
	int size[4];
	unsigned char *const out = static_cast<unsigned char *>(stbi_memglob) + stbi_memglobUsed;
	if (!t6_jpeg_planes(j->img_buffer, static_cast<unsigned int>(j->img_buffer_end - j->img_buffer), out,
			stbi_memglobSize - stbi_memglobUsed, size))
		return nullptr;
	*width = size[0];
	*height = size[1];
	*uvWidth = size[2];
	*uvHeight = size[3];
	stbi_memglobUsed += size[0] * size[1] + size[2] * size[3] * 2;
	return out;
}
#endif
