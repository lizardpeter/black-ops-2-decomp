// The game's glyphs drawn again at another size (P0120, B0206).
//
// All the fonts are in one texture made for a 720-line screen: the menus' letters are 19 texels high and were stretched
// to the screen. The fonts are one typeface at several sizes (and slanted, for the italics), so every size is drawn
// from the largest one's outlines:
//
// 1. An outline is recovered from a glyph's texels. Each texel holds how much of it the letter covers; the outline is
//    the 0.5 level of a finer field, corrected until what it covers in each texel is what the texel says. A light
//    smoothing keeps it from following the texel grid.
// 2. Each size's glyphs are drawn from the largest size's outlines, placed on the glyph's own extent, so the text's
//    layout does not change. A font whose shapes are different (the console's, whose strokes are thinner than a texel, so
//    they have no outline) is only enlarged smoothly.
#ifdef T6_STORE
#include "enhanced/font_outlines.h"
#include "gfx_d3d/r_font.h"

#include <stdlib.h>
#include <string.h>

namespace {

const int FINE = 6;          // the field's samples per texel, on each axis
const int BORDER = 2;        // empty texels around a glyph
const int STEPS = 12;
const int SPECK = 3;
const float SMOOTHING = 0.1f;
const float SLANT = 0.364f;  // the italics' (20 degrees), measured
const float SAME_FONT = 0.12f;  // how far (root mean square) its glyphs may be from the large one's
const int MAX_FONTS = 16;

inline float Abs(float v) { return v < 0.0f ? -v : v; }
inline float Min(float a, float b) { return a < b ? a : b; }
inline float Max(float a, float b) { return a > b ? a : b; }
inline float Sqrt(float v) { return __builtin_sqrtf(v); }
inline int Floor(float v) { const int i = (int)v; return (float)i > v ? i - 1 : i; }

struct Outline  // one glyph's coverage at FINE times its size
{
	float *cover;        // wide x high, without the border
	int wide, high;
	float left[2], right[2];  // the extent, upright and slanted
	float top, bottom;
};

// Catmull-Rom weights at f past the second of four samples
void CubicWeights(float f, float *w)
{
	w[0] = ((-0.5f * f + 1.0f) * f - 0.5f) * f;
	w[1] = (1.5f * f - 2.5f) * f * f + 1.0f;
	w[2] = ((-1.5f * f + 2.0f) * f + 0.5f) * f;
	w[3] = (0.5f * f - 0.5f) * f * f;
}

// Adds scale * `in` (w x h) enlarged FINE times to `out`; `row` holds w * FINE floats * h
void AddEnlarged(const float *in, int w, int h, float scale, float *out, float *across)
{
	const int wide = w * FINE;
	float weight[FINE][4];
	int start[FINE];
	for (int i = 0; i < FINE; ++i)
	{
		const float s = ((float)i + 0.5f) / (float)FINE - 0.5f;
		start[i] = Floor(s) - 1;
		CubicWeights(s - (float)Floor(s), weight[i]);
	}
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x)
			for (int i = 0; i < FINE; ++i)
			{
				float v = 0.0f;
				for (int k = 0; k < 4; ++k)
				{
					const int at = x + start[i] + k;
					if (at >= 0 && at < w)
						v += weight[i][k] * in[y * w + at];
				}
				across[y * wide + x * FINE + i] = v * scale;
			}
	for (int y = 0; y < h; ++y)
		for (int j = 0; j < FINE; ++j)
			for (int k = 0; k < 4; ++k)
			{
				const int at = y + start[j] + k;
				if (at < 0 || at >= h)
					continue;
				const float f = weight[j][k];
				const float *from = across + at * wide;
				float *to = out + (y * FINE + j) * wide;
				for (int x = 0; x < wide; ++x)
					to[x] += f * from[x];
			}
}

// How much of each fine sample is inside the field's 0.5 level, from its distance to it along the slope
void Coverage(const float *field, int wide, int high, float *cover)
{
	memset(cover, 0, sizeof(float) * (__SIZE_TYPE__)(wide * high));
	for (int y = 1; y < high - 1; ++y)
	{
		const float *f = field + y * wide;
		float *c = cover + y * wide;
		for (int x = 1; x < wide - 1; ++x)
		{
			const float dx = (f[x + 1] - f[x - 1]) * 0.5f, dy = (f[x + wide] - f[x - wide]) * 0.5f;
			const float slope = Sqrt(dx * dx + dy * dy);
			c[x] = Min(1.0f, Max(0.0f, (f[x] - 0.5f) / Max(slope, 1e-3f) + 0.5f));
		}
	}
}

void Smooth(float *field, int wide, int high, float *spare)
{
	const float side = SMOOTHING, middle = 1.0f - 2.0f * SMOOTHING;
	memcpy(spare, field, sizeof(float) * (__SIZE_TYPE__)(wide * high));
	for (int y = 0; y < high; ++y)
		for (int x = 1; x < wide - 1; ++x)
			spare[y * wide + x] = middle * field[y * wide + x] + side * (field[y * wide + x - 1] + field[y * wide + x + 1]);
	for (int y = 1; y < high - 1; ++y)
		for (int x = 0; x < wide; ++x)
			field[y * wide + x] = middle * spare[y * wide + x] + side * (spare[(y - 1) * wide + x] + spare[(y + 1) * wide + x]);
}

// Where two strokes meet in a gap narrower than a texel, the outline breaks up into specks. Each patch of ink or of
// background under SPECK texels takes the colour around it. `patch` and `stack` hold an int per sample.
void RemoveSpecks(float *cover, int wide, int high, int *patch, int *stack)
{
	const int count = wide * high;
	for (int i = 0; i < count; ++i)
		patch[i] = 0;
	for (int first = 0; first < count; ++first)
	{
		if (patch[first])
			continue;
		const bool ink = cover[first] >= 0.5f;
		int size = 0, done = 0;
		stack[size++] = first;
		patch[first] = 1;
		while (done < size)
		{
			const int at = stack[done++], x = at % wide, y = at / wide;
			const int next[4] = {x > 0 ? at - 1 : -1, x < wide - 1 ? at + 1 : -1, y > 0 ? at - wide : -1,
			                     y < high - 1 ? at + wide : -1};
			for (int k = 0; k < 4; ++k)
				if (next[k] >= 0 && !patch[next[k]] && (cover[next[k]] >= 0.5f) == ink)
				{
					patch[next[k]] = 1;
					stack[size++] = next[k];
				}
		}
		if (size >= SPECK * FINE * FINE)
			continue;
		for (int k = 0; k < size; ++k)
			for (int dy = -1; dy <= 1; ++dy)
				for (int dx = -1; dx <= 1; ++dx)
				{
					const int x = stack[k] % wide + dx, y = stack[k] / wide + dy;
					if (x >= 0 && x < wide && y >= 0 && y < high)
						cover[y * wide + x] = ink ? 0.0f : 1.0f;
				}
	}
}

struct Rect { int x, y, w, h; };

int Round(float v) { return Floor(v + 0.5f); }

Rect GlyphRect(const Glyph *glyph, int width, int height)
{
	Rect r = {Round(glyph->s0 * (float)width), Round(glyph->t0 * (float)height), 0, 0};
	r.w = Round(glyph->s1 * (float)width) - r.x;
	r.h = Round(glyph->t1 * (float)height) - r.y;
	if (glyph->pixelWidth == 0 || glyph->pixelHeight == 0 || r.w <= 0 || r.h <= 0 || r.x < 0 || r.y < 0 ||
	    r.x + r.w > width || r.y + r.h > height)
		r.w = r.h = 0;
	return r;
}

// Where the covered part of each row begins and ends, the extent slanted by `slant`
void Extent(Outline *o, int which, float slant)
{
	float left = 1e9f, right = -1e9f, top = 1e9f, bottom = -1e9f;
	for (int y = 0; y < o->high; ++y)
	{
		const float *row = o->cover + y * o->wide;
		int a = 0, b = o->wide - 1;
		while (a < o->wide && row[a] < 0.5f)
			++a;
		if (a == o->wide)
			continue;
		while (row[b] < 0.5f)
			--b;
		const float shift = ((float)(o->high - y) - 0.5f) * slant;
		left = Min(left, (float)a + shift);
		right = Max(right, (float)(b + 1) + shift);
		top = Min(top, (float)y);
		bottom = Max(bottom, (float)(y + 1));
	}
	o->left[which] = left;
	o->right[which] = right;
	o->top = top;
	o->bottom = bottom;
}

bool Trace(const unsigned char *pixels, int width, const Rect &r, Outline *o)
{
	const int w = r.w + 2 * BORDER, h = r.h + 2 * BORDER, wide = w * FINE, high = h * FINE;
	const __SIZE_TYPE__ coarse = (__SIZE_TYPE__)(w * h), fine = (__SIZE_TYPE__)(wide * high);
	o->wide = r.w * FINE;
	o->high = r.h * FINE;
	o->cover = (float *)malloc(sizeof(float) * (__SIZE_TYPE__)(o->wide * o->high));
	float *work = (float *)malloc(sizeof(float) * (2 * coarse + 3 * fine));
	if (!o->cover || !work)
	{
		free(o->cover);
		free(work);
		o->cover = nullptr;
		return false;
	}
	float *want = work, *miss = want + coarse, *field = miss + coarse, *cover = field + fine, *spare = cover + fine;
	memset(want, 0, sizeof(float) * coarse);
	memset(field, 0, sizeof(float) * fine);
	for (int y = 0; y < r.h; ++y)
		for (int x = 0; x < r.w; ++x)
			want[(y + BORDER) * w + x + BORDER] = (float)pixels[(r.y + y) * width + r.x + x] * (1.0f / 255.0f);
	AddEnlarged(want, w, h, 1.0f, field, spare);
	for (int step = 0; step < STEPS; ++step)
	{
		Coverage(field, wide, high, cover);
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x)
			{
				float sum = 0.0f;
				for (int j = 0; j < FINE; ++j)
				{
					const float *row = cover + (y * FINE + j) * wide + x * FINE;
					for (int i = 0; i < FINE; ++i)
						sum += row[i];
				}
				miss[y * w + x] = want[y * w + x] - sum * (1.0f / (float)(FINE * FINE));
			}
		AddEnlarged(miss, w, h, 1.0f, field, spare);
		Smooth(field, wide, high, spare);
	}
	Coverage(field, wide, high, cover);
	static_assert(sizeof(int) == sizeof(float), "the field's and the spare samples hold the patches");
	RemoveSpecks(cover, wide, high, (int *)field, (int *)spare);
	for (int y = 0; y < o->high; ++y)
		memcpy(o->cover + y * o->wide, cover + (y + BORDER * FINE) * wide + BORDER * FINE, sizeof(float) * (__SIZE_TYPE__)o->wide);
	free(work);
	Extent(o, 0, 0.0f);
	Extent(o, 1, SLANT);
	return o->right[0] > o->left[0];
}

// The glyph's own texels, enlarged smoothly
bool Enlarge(const unsigned char *pixels, int width, const Rect &r, Outline *o)
{
	o->wide = r.w * FINE;
	o->high = r.h * FINE;
	const __SIZE_TYPE__ coarse = (__SIZE_TYPE__)(r.w * r.h), fine = coarse * FINE * FINE;
	o->cover = (float *)malloc(sizeof(float) * fine);
	float *work = (float *)malloc(sizeof(float) * (coarse + fine));
	if (o->cover && work)
	{
		for (int y = 0; y < r.h; ++y)
			for (int x = 0; x < r.w; ++x)
				work[y * r.w + x] = (float)pixels[(r.y + y) * width + r.x + x] * (1.0f / 255.0f);
		memset(o->cover, 0, sizeof(float) * fine);
		AddEnlarged(work, r.w, r.h, 1.0f, o->cover, work + coarse);
		for (__SIZE_TYPE__ i = 0; i < fine; ++i)
			o->cover[i] = Min(1.0f, Max(0.0f, o->cover[i]));
		free(work);
		return true;
	}
	free(o->cover);
	free(work);
	o->cover = nullptr;
	return false;
}

// The outline's average coverage over a box centred on (x, y), in its own samples; the box is at most a few wide
float Sample(const Outline *o, float x, float y)
{
	x -= 0.5f;
	y -= 0.5f;
	const int ix = Floor(x), iy = Floor(y);
	const float fx = x - (float)ix, fy = y - (float)iy;
	float v[2][2];
	for (int j = 0; j < 2; ++j)
		for (int i = 0; i < 2; ++i)
		{
			const int sx = ix + i, sy = iy + j;
			v[j][i] = sx < 0 || sy < 0 || sx >= o->wide || sy >= o->high ? 0.0f : o->cover[sy * o->wide + sx];
		}
	return (v[0][0] * (1.0f - fx) + v[0][1] * fx) * (1.0f - fy) + (v[1][0] * (1.0f - fx) + v[1][1] * fx) * fy;
}

struct Placement  // outline position = scale * texel position + offset
{
	float scaleX, offsetX, scaleY, offsetY, slant;
};

// The outline's extent put on that of the glyph's own texels
bool Place(const unsigned char *pixels, int width, const Rect &r, const Outline *o, int slanted, Placement *p)
{
	float left = -1.0f, right = 0.0f, top = -1.0f, bottom = 0.0f;
	for (int x = 0; x < r.w; ++x)
	{
		int most = 0;
		for (int y = 0; y < r.h; ++y)
			if (pixels[(r.y + y) * width + r.x + x] > most)
				most = pixels[(r.y + y) * width + r.x + x];
		if (most < 16)
			continue;
		if (left < 0.0f)
			left = (float)(x + 1) - (float)most * (1.0f / 255.0f);
		right = (float)x + (float)most * (1.0f / 255.0f);
	}
	for (int y = 0; y < r.h; ++y)
	{
		int most = 0;
		for (int x = 0; x < r.w; ++x)
			if (pixels[(r.y + y) * width + r.x + x] > most)
				most = pixels[(r.y + y) * width + r.x + x];
		if (most < 16)
			continue;
		if (top < 0.0f)
			top = (float)(y + 1) - (float)most * (1.0f / 255.0f);
		bottom = (float)y + (float)most * (1.0f / 255.0f);
	}
	if (left < 0.0f || right - left < 0.25f || bottom - top < 0.25f)
		return false;
	p->scaleX = (o->right[slanted] - o->left[slanted]) / (right - left);
	p->offsetX = o->left[slanted] - left * p->scaleX;
	p->scaleY = (o->bottom - o->top) / (bottom - top);
	p->offsetY = o->top - top * p->scaleY;
	p->slant = slanted ? SLANT : 0.0f;
	return true;
}

// The outline's coverage of one square: (x, y) its middle and size its sides, in the glyph's texels
float Draw(const Outline *o, const Placement *p, float x, float y, float sizeX, float sizeY)
{
	int across = (int)(sizeX * p->scaleX) + 1, down = (int)(sizeY * p->scaleY) + 1;
	across = across < 2 ? 2 : across > 32 ? 32 : across;
	down = down < 2 ? 2 : down > 32 ? 32 : down;
	float sum = 0.0f;
	for (int j = 0; j < down; ++j)
	{
		const float sy = (y + (((float)j + 0.5f) / (float)down - 0.5f) * sizeY) * p->scaleY + p->offsetY;
		const float shift = ((float)o->high - sy) * p->slant;
		for (int i = 0; i < across; ++i)
			sum += Sample(o, (x + (((float)i + 0.5f) / (float)across - 0.5f) * sizeX) * p->scaleX + p->offsetX - shift, sy);
	}
	return sum / (float)(across * down);
}

float Difference(const unsigned char *pixels, int width, const Rect &r, const Outline *o, const Placement *p)
{
	float sum = 0.0f;
	for (int y = 0; y < r.h; ++y)
		for (int x = 0; x < r.w; ++x)
		{
			const float d = Draw(o, p, (float)x + 0.5f, (float)y + 0.5f, 1.0f, 1.0f) -
			                (float)pixels[(r.y + y) * width + r.x + x] * (1.0f / 255.0f);
			sum += d * d;
		}
	return Sqrt(sum / (float)(r.w * r.h));
}

struct Atlas
{
	const unsigned char *pixels;
	int width, height;
	unsigned char *out;
	int outWidth, outHeight;
	const Font_s *large;       // the font every other is drawn from
	Outline *outlines;         // its glyphs'
	const Font_s *font;        // the font being drawn
	int slanted;               // -1: not the large one's typeface
};

void TraceGlyph(void *data, int index)
{
	Atlas *a = (Atlas *)data;
	const Rect r = GlyphRect(&a->large->glyphs[index], a->width, a->height);
	if (r.w)
		Trace(a->pixels, a->width, r, &a->outlines[index]);
}

const Outline *LargeOutline(const Atlas *a, unsigned short letter)
{
	for (int i = 0; i < a->large->glyphCount; ++i)
		if (a->large->glyphs[i].letter == letter)
			return a->outlines[i].cover && a->outlines[i].right[0] > a->outlines[i].left[0] ? &a->outlines[i] : nullptr;
	return nullptr;
}

void DrawGlyph(void *data, int index)
{
	const Atlas *a = (const Atlas *)data;
	const Glyph *glyph = &a->font->glyphs[index];
	const Rect r = GlyphRect(glyph, a->width, a->height);
	if (!r.w)
		return;
	const Outline *o = a->slanted >= 0 ? LargeOutline(a, glyph->letter) : nullptr;
	Placement p;
	Outline own = {};
	if (a->font == a->large && o)
	{
		p.scaleX = p.scaleY = (float)FINE;
		p.offsetX = p.offsetY = p.slant = 0.0f;
	}
	else if (!o || !Place(a->pixels, a->width, r, o, a->slanted, &p))
	{
		if (!Enlarge(a->pixels, a->width, r, &own))
			return;
		o = &own;
		p.scaleX = p.scaleY = (float)FINE;
		p.offsetX = p.offsetY = p.slant = 0.0f;
	}
	const float stepX = (float)a->width / (float)a->outWidth, stepY = (float)a->height / (float)a->outHeight;
	const int x0 = Floor((float)r.x / stepX + 0.001f), x1 = -Floor(-(float)(r.x + r.w) / stepX + 0.001f);
	const int y0 = Floor((float)r.y / stepY + 0.001f), y1 = -Floor(-(float)(r.y + r.h) / stepY + 0.001f);
	const int inside0 = -Floor(-(float)r.x / stepX + 0.001f), inside1 = Floor((float)(r.x + r.w) / stepX + 0.001f);
	for (int y = -Floor(-(float)r.y / stepY + 0.001f); y < Floor((float)(r.y + r.h) / stepY + 0.001f); ++y)
		if (inside1 > inside0)
			memset(&a->out[y * a->outWidth + inside0], 0, (__SIZE_TYPE__)(inside1 - inside0));
	for (int y = y0; y < y1 && y < a->outHeight; ++y)
		for (int x = x0; x < x1 && x < a->outWidth; ++x)
		{
			const float v = Draw(o, &p, ((float)x + 0.5f) * stepX - (float)r.x, ((float)y + 0.5f) * stepY - (float)r.y, stepX, stepY);
			const int level = (int)(v * 255.0f + 0.5f);
			unsigned char *at = &a->out[y * a->outWidth + x];
			if (level > *at)
				*at = (unsigned char)(level > 255 ? 255 : level);
		}
	free(own.cover);
}

// Upright (0), slanted (1) or neither (-1): the middle difference over the letters and digits
int MatchFont(const Atlas *a, const Font_s *font)
{
	int found = -1;
	float least = SAME_FONT;
	for (int slanted = 0; slanted < 2; ++slanted)
	{
		float seen[64];
		int count = 0;
		for (int i = 0; i < font->glyphCount && count < 64; ++i)
		{
			const Glyph *glyph = &font->glyphs[i];
			const unsigned c = glyph->letter;
			if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')))
				continue;
			const Rect r = GlyphRect(glyph, a->width, a->height);
			const Outline *o = LargeOutline(a, glyph->letter);
			Placement p;
			if (!r.w || !o || !Place(a->pixels, a->width, r, o, slanted, &p))
				continue;
			const float d = Difference(a->pixels, a->width, r, o, &p);
			int k = count++;
			for (; k > 0 && seen[k - 1] > d; --k)
				seen[k] = seen[k - 1];
			seen[k] = d;
		}
		if (count > 0 && seen[count / 2] < least)
		{
			least = seen[count / 2];
			found = slanted;
		}
	}
	return found;
}
}

bool DrawFontAtlas(const unsigned char *pixels, int width, int height, const Font_s *const *fonts, int fontCount,
                   unsigned char *out, int outWidth, int outHeight, FontParallelFor parallelFor)
{
	Atlas a = {pixels, width, height, out, outWidth, outHeight, nullptr, nullptr, nullptr, 0};
	for (int i = 0; i < fontCount; ++i)
		if (!a.large || fonts[i]->pixelHeight > a.large->pixelHeight)
			a.large = fonts[i];
	if (!a.large || a.large->glyphCount <= 0)
		return false;
	const __SIZE_TYPE__ bytes = sizeof(Outline) * (__SIZE_TYPE__)a.large->glyphCount;
	a.outlines = (Outline *)malloc(bytes);
	if (!a.outlines)
		return false;
	memset(a.outlines, 0, bytes);
	// what no font given here uses keeps its texels
	for (int y = 0; y < outHeight; ++y)
	{
		const unsigned char *const row = pixels + (int)((long long)(2 * y + 1) * height / (2 * outHeight)) * width;
		for (int x = 0; x < outWidth; ++x)
			out[y * outWidth + x] = row[(int)((long long)(2 * x + 1) * width / (2 * outWidth))];
	}
	parallelFor(TraceGlyph, &a, a.large->glyphCount);
	for (int i = 0; i < fontCount; ++i)
	{
		a.font = fonts[i];
		a.slanted = a.font == a.large ? 0 : MatchFont(&a, a.font);
		parallelFor(DrawGlyph, &a, a.font->glyphCount);
	}
	for (int i = 0; i < a.large->glyphCount; ++i)
		free(a.outlines[i].cover);
	free(a.outlines);
	return true;
}
#endif
