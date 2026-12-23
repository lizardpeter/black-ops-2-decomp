// The HUD's pictures drawn from shapes (P0122): art/hud/*.svg, packed by tools/art/pack.py into
// enhanced/gfx_d3d/hud_art_data.cpp and drawn by enhanced/gfx_d3d/vector_art.cpp.
#pragma once

struct ArtStop { float at, r, g, b, a; };
struct ArtPaint  // the colour at (x, y): that of its stops at u = a x + c y + e (straight), or at |(u, b x + d y + f)|
{
	int round, firstStop, stopCount;
	float a, b, c, d, e, f;
};
struct ArtLetter  // one of the typeface's, and where its outline goes: x' = xx x + xy y + x0, y' = yy y + y0
{
	unsigned letter;
	float xx, xy, x, yy, y;
};
struct ArtShape  // drawn over the ones before it
{
	int firstLetter, letterCount;  // the typeface's letters, if its file is here
	int firstLine, lineCount;      // else, or for a shape that isn't letters, these lines
	int paint, masks[3];  // indices; -1: no mask. A mask's alpha multiplies the shape's.
	float blur;           // the standard deviation
};
struct ArtPicture
{
	const char *name;     // the game's image
	int width, height;    // its size there, and the shapes' units
	int firstShape, shapeCount;
};
extern const ArtPicture g_artPictures[];
extern const int g_artPictureCount;
extern const ArtShape g_artShapes[];
extern const ArtPaint g_artPaints[];
extern const ArtStop g_artStops[];
extern const float g_artLines[];
extern const ArtLetter g_artLetters[];

const ArtPicture *FindArt(const char *imageName);

// The picture `scale` times its size as RGBA bytes, rows top down; `out` holds 4 * width * height * scale * scale.
// Where nothing is drawn the colour is the first shape's, so a filter at an edge doesn't darken it. `file` is the
// typeface's font file or null. It is used if its digits look like the drawn ones (art/hud has both). False without
// memory, or without the file for a picture with words, which have no lines of their own.
bool DrawArt(const ArtPicture *art, int scale, unsigned char *out, const unsigned char *file, unsigned fileSize);
bool ArtHasLetters(const ArtPicture *art);
