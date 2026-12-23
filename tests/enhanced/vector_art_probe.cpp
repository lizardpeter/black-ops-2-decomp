// Builds the picture drawing for the host with the pictures in ART_DATA (test_vector_art.py).
#include "enhanced/gfx_d3d/coverage.cpp"
#include "enhanced/gfx_d3d/font_file.cpp"
#include "enhanced/gfx_d3d/icon_originals.cpp"
#include "enhanced/gfx_d3d/vector_art.cpp"
#include ART_DATA

extern "C" int Probe(const char *name, int scale, unsigned char *out, int size, const unsigned char *file, unsigned fileSize)
{
	const ArtPicture *const art = FindArt(name);
	return art && size == 4 * art->width * art->height * scale * scale && DrawArt(art, scale, out, file, fileSize);
}

extern "C" bool Decode(const unsigned char *blocks, unsigned rowPitch, int w, int h, unsigned format, unsigned char *out)
{
	return DecodeBlocks(blocks, rowPitch, w, h, format, out);
}

// Each scale x scale square's average, its colour times its opacity, 0 to 1
extern "C" void Average(const unsigned char *in, int width, int height, int scale, float *out)
{
	memset(out, 0, sizeof(float) * 4 * (__SIZE_TYPE__)(width * height));
	for (int y = 0; y < height * scale; ++y)
		for (int x = 0; x < width * scale; ++x, in += 4)
			for (int c = 0; c < 4; ++c)
				out[4 * (y / scale * width + x / scale) + c] +=
					(float)(in[c] * (c < 3 ? in[3] : 255)) / (float)(255 * 255 * scale * scale);
}
