// enhanced/gfx_d3d/font_outlines.cpp: the game's glyphs drawn again at another size (P0120).
#pragma once

struct Font_s;

// Runs job(data, 0 .. count - 1), in any order and on any threads, and returns when all are done.
typedef void (*FontParallelFor)(void (*job)(void *data, int index), void *data, int count);

// Draws every glyph of `fonts` (all in the one-channel texture `pixels`, width x height) into `out`, outWidth x
// outHeight, at the same texture coordinates. The rest of the texture is copied as it is. False (out untouched) without memory or fonts.
// `file` is the typeface's own font file (TrueType) or null; it is used if its letters are the fonts'.
bool DrawFontAtlas(const unsigned char *pixels, int width, int height, const Font_s *const *fonts, int fontCount,
                   unsigned char *out, int outWidth, int outHeight, FontParallelFor parallelFor,
                   const unsigned char *file, unsigned fileSize);
