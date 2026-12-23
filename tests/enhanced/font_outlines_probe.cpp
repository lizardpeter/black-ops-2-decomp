// Builds enhanced/gfx_d3d/font_outlines.cpp for the host (test_font_atlas.py).
#include "enhanced/gfx_d3d/coverage.cpp"
#include "enhanced/gfx_d3d/font_file.cpp"
#include "enhanced/gfx_d3d/font_outlines.cpp"

static void Serial(void (*job)(void *data, int index), void *data, int count)
{
	for (int i = 0; i < count; ++i)
		job(data, i);
}

extern "C" int Probe(const unsigned char *pixels, int width, int height, const Font_s *const *fonts, int fontCount,
                     unsigned char *out, int outWidth, int outHeight, const unsigned char *file, unsigned fileSize)
{
	return DrawFontAtlas(pixels, width, height, fonts, fontCount, out, outWidth, outHeight, Serial, file, fileSize);
}
