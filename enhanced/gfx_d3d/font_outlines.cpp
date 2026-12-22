// The game's glyphs drawn again at another size (P0120, B0206).
//
// All the fonts are in one texture made for a 720-line screen: the menus' letters are 19 texels high and were stretched
// to the screen. The fonts are one typeface at several sizes (and slanted, for the italics), so every size is drawn
// from one set of outlines, those of the largest one's glyphs. They are the typeface's own if its file is at hand
// (font_file.cpp, P0121) and its letters are the game's: the game's were drawn from Agency FB Bold. Without it:
//
// 1. An outline is recovered from a glyph's texels. Each texel holds how much of it the letter covers; the outline is
//    the 0.5 level of a finer field, corrected until what it covers in each texel is what the texel says. A light
//    smoothing keeps it from following the texel grid.
// 2. Each size's glyphs are drawn from the largest size's outlines, placed on the glyph's own extent, so the text's
//    layout does not change. A font whose shapes are different (the console's, whose strokes are thinner than a texel, so
//    they have no outline) is only enlarged smoothly.
#ifdef T6_STORE
#include "enhanced/font_file.h"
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
const float SAME_FONT = 0.12f;  // how far (root mean square) its glyphs may be from the outlines
const float SAME_GLYPH = 0.25f;  // and how far one glyph the font file has
const int PLACE_STEPS = 3;

inline float Abs(float v) { return v < 0.0f ? -v : v; }
inline float Min(float a, float b) { return a < b ? a : b; }
inline float Max(float a, float b) { return a > b ? a : b; }
inline float Sqrt(float v) { return __builtin_sqrtf(v); }
inline int Floor(float v) { const int i = (int)v; return (float)i > v ? i - 1 : i; }

struct Outline  // one glyph's: lines from the font file, or its coverage at FINE times its size
{
	float *lines;        // x0 y0 x1 y1 each, in the file's units with y 0 the baseline; null: `cover`
	int lineCount;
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

// The coverage of w x h squares by the outline's lines, a row of `cover` after another, each w + 2 long. The square
// (0, 0) begins at (x, y) and each is sizeX x sizeY, in the glyph's texels. Every line adds to each square its height in
// that row times the part of the square to its right, as a difference from the square before; the sum along the row then
// is the coverage, exactly.
void DrawLines(const Outline *o, const Placement *p, float x, float y, float sizeX, float sizeY, int w, int h, float *cover)
{
	const int stride = w + 2;
	const float limit = (float)w;
	memset(cover, 0, sizeof(float) * (__SIZE_TYPE__)(stride * h));
	for (int i = 0; i < o->lineCount; ++i)
	{
		const float *const l = o->lines + 4 * i;
		const float ax = (((l[0] - l[1] * p->slant) - p->offsetX) / p->scaleX - x) / sizeX, ay = ((l[1] - p->offsetY) / p->scaleY - y) / sizeY;
		const float bx = (((l[2] - l[3] * p->slant) - p->offsetX) / p->scaleX - x) / sizeX, by = ((l[3] - p->offsetY) / p->scaleY - y) / sizeY;
		if (ay == by)
			continue;
		const bool down = ay < by;
		const float top = down ? ay : by, bottom = down ? by : ay, topX = down ? ax : bx;
		const float slope = (bx - ax) / (by - ay);
		for (int row = top < 0.0f ? 0 : (int)top; row < h && (float)row < bottom; ++row)
		{
			const float from = Max(top, (float)row), to = Min(bottom, (float)(row + 1));
			if (to <= from)
				continue;
			const float x0 = Min(limit, Max(0.0f, topX + (from - top) * slope));
			const float x1 = Min(limit, Max(0.0f, topX + (to - top) * slope));
			const float left = Min(x0, x1), right = Max(x0, x1), height = down ? to - from : from - to;
			float *const at = cover + row * stride;
			float before = 0.0f, passed = 0.0f;  // the last square's coverage; the height of the line's part left of this one
			int c = (int)left;
			for (; (float)c < right || c == (int)left; ++c)
			{
				const float in0 = Max(left, (float)c), in1 = Min(right, (float)(c + 1));
				const float part = right > left ? height * (in1 - in0) / (right - left) : height;
				const float now = passed + part * ((float)(c + 1) - 0.5f * (in0 + in1));
				at[c] += now - before;
				before = now;
				passed += part;
			}
			at[c] += height - before;
		}
	}
	for (int row = 0; row < h; ++row)
	{
		float sum = 0.0f;
		for (int c = 0; c < stride; ++c)
		{
			sum += cover[row * stride + c];
			cover[row * stride + c] = Min(1.0f, Abs(sum));
		}
	}
}

struct Edges { float left, right, top, bottom; };

// Where a picture's covered part begins and ends, from the most covered square of each column and row
bool FindEdges(const float *cover, int stride, int w, int h, Edges *e)
{
	e->left = e->top = -1.0f;
	for (int across = 0; across < 2; ++across)
		for (int i = 0; i < (across ? h : w); ++i)
		{
			float most = 0.0f;
			for (int k = 0; k < (across ? w : h); ++k)
				most = Max(most, across ? cover[i * stride + k] : cover[k * stride + i]);
			if (most < 1.0f / 16.0f)
				continue;
			float *const first = across ? &e->top : &e->left;
			if (*first < 0.0f)
				*first = (float)(i + 1) - most;
			*(across ? &e->bottom : &e->right) = (float)i + most;
		}
	return e->left >= 0.0f && e->right - e->left >= 0.25f && e->bottom - e->top >= 0.25f;
}

// The outline's extent put on that of the glyph's own texels. A slanted or round edge seems to begin later than it
// does; the font file's outline is drawn and put where its edges seem to be where the texels' do.
bool Place(const unsigned char *pixels, int width, const Rect &r, const Outline *o, int slanted, Placement *p)
{
	const int stride = r.w + 2;
	float *const cover = (float *)malloc(sizeof(float) * (__SIZE_TYPE__)(stride * r.h));
	if (!cover)
		return false;
	for (int y = 0; y < r.h; ++y)
		for (int x = 0; x < r.w; ++x)
			cover[y * stride + x] = (float)pixels[(r.y + y) * width + r.x + x] * (1.0f / 255.0f);
	Edges want, at;
	const bool found = FindEdges(cover, stride, r.w, r.h, &want);
	if (found)
	{
		at = want;
		for (int step = 0;; ++step)
		{
			p->scaleX = (o->right[slanted] - o->left[slanted]) / (at.right - at.left);
			p->offsetX = o->left[slanted] - at.left * p->scaleX;
			p->scaleY = (o->bottom - o->top) / (at.bottom - at.top);
			p->offsetY = o->top - at.top * p->scaleY;
			p->slant = slanted ? SLANT : 0.0f;
			Edges seen;
			if (!o->lines || step == PLACE_STEPS)
				break;
			DrawLines(o, p, 0.0f, 0.0f, 1.0f, 1.0f, r.w, r.h, cover);
			if (!FindEdges(cover, stride, r.w, r.h, &seen))
				break;
			const Edges next = {at.left + want.left - seen.left, at.right + want.right - seen.right,
			                    at.top + want.top - seen.top, at.bottom + want.bottom - seen.bottom};
			// never by more than the texel an edge is in
			if (Abs(next.left - want.left) > 1.0f || Abs(next.right - want.right) > 1.0f || Abs(next.top - want.top) > 1.0f ||
			    Abs(next.bottom - want.bottom) > 1.0f || next.right - next.left < 0.25f || next.bottom - next.top < 0.25f)
				break;
			at = next;
		}
	}
	free(cover);
	return found;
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

// The extent of the font file's outline, as Extent's
bool LinesExtent(Outline *o)
{
	o->left[0] = o->left[1] = o->top = 1e9f;
	o->right[0] = o->right[1] = o->bottom = -1e9f;
	for (int i = 0; i < 2 * o->lineCount; ++i)
	{
		const float x = o->lines[2 * i], y = o->lines[2 * i + 1], slanted = x - y * SLANT;
		o->left[0] = Min(o->left[0], x);
		o->right[0] = Max(o->right[0], x);
		o->left[1] = Min(o->left[1], slanted);
		o->right[1] = Max(o->right[1], slanted);
		o->top = Min(o->top, y);
		o->bottom = Max(o->bottom, y);
	}
	return o->right[0] > o->left[0] && o->bottom > o->top;
}

float Difference(const unsigned char *pixels, int width, const Rect &r, const Outline *o, const Placement *p)
{
	float sum = 0.0f, *cover = nullptr;
	if (o->lines)
	{
		cover = (float *)malloc(sizeof(float) * (__SIZE_TYPE__)((r.w + 2) * r.h));
		if (!cover)
			return 1.0f;
		DrawLines(o, p, 0.0f, 0.0f, 1.0f, 1.0f, r.w, r.h, cover);
	}
	for (int y = 0; y < r.h; ++y)
		for (int x = 0; x < r.w; ++x)
		{
			const float d = (cover ? cover[y * (r.w + 2) + x] : Draw(o, p, (float)x + 0.5f, (float)y + 0.5f, 1.0f, 1.0f)) -
			                (float)pixels[(r.y + y) * width + r.x + x] * (1.0f / 255.0f);
			sum += d * d;
		}
	free(cover);
	return Sqrt(sum / (float)(r.w * r.h));
}

struct Atlas
{
	const unsigned char *pixels;
	int width, height;
	unsigned char *out;
	int outWidth, outHeight;
	const unsigned char *file;  // the typeface's, or null
	unsigned fileSize;
	const Font_s *large;       // the font whose glyphs are the outlines'
	Outline *outlines;
	const Font_s *font;        // the font being drawn
	int slanted;               // -1: not the large one's typeface
};

void TraceGlyph(void *data, int index)
{
	Atlas *a = (Atlas *)data;
	const Rect r = GlyphRect(&a->large->glyphs[index], a->width, a->height);
	if (r.w && !a->outlines[index].lines)
		Trace(a->pixels, a->width, r, &a->outlines[index]);
}

bool IsLetter(unsigned c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }

void AddInOrder(float *seen, int count, float value)
{
	for (; count > 0 && seen[count - 1] > value; --count)
		seen[count] = seen[count - 1];
	seen[count] = value;
}

// The file's outlines for the glyphs they look like. If the letters and digits as a whole don't, it is another font.
void ReadFile(Atlas *a)
{
	float seen[64];
	int count = 0;
	for (int i = 0; i < a->large->glyphCount; ++i)
	{
		Outline *const o = &a->outlines[i];
		const Rect r = GlyphRect(&a->large->glyphs[i], a->width, a->height);
		const unsigned letter = a->large->glyphs[i].letter;
		Placement p;
		float d = 1.0f;
		if (!r.w)
			continue;
		o->lines = FontFileOutline(a->file, a->fileSize, letter, &o->lineCount);
		if (o->lines && LinesExtent(o) && Place(a->pixels, a->width, r, o, 0, &p))
			d = Difference(a->pixels, a->width, r, o, &p);
		if (IsLetter(letter) && count < 64)
			AddInOrder(seen, count++, d);
		if (d > SAME_GLYPH)
		{
			free(o->lines);
			o->lines = nullptr;
		}
	}
	if (count && seen[count / 2] < SAME_FONT)
		return;
	for (int i = 0; i < a->large->glyphCount; ++i)
	{
		free(a->outlines[i].lines);
		a->outlines[i].lines = nullptr;
	}
}

const Outline *LargeOutline(const Atlas *a, unsigned short letter)
{
	for (int i = 0; i < a->large->glyphCount; ++i)
		if (a->large->glyphs[i].letter == letter)
		{
			const Outline *const o = &a->outlines[i];
			return (o->lines || o->cover) && o->right[0] > o->left[0] ? o : nullptr;
		}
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
	if (a->font == a->large && o && !o->lines)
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
	float *cover = nullptr;
	if (o->lines)
	{
		cover = (float *)malloc(sizeof(float) * (__SIZE_TYPE__)((x1 - x0 + 2) * (y1 - y0)));
		if (!cover)
			return;
		DrawLines(o, &p, (float)x0 * stepX - (float)r.x, (float)y0 * stepY - (float)r.y, stepX, stepY, x1 - x0, y1 - y0, cover);
	}
	for (int y = y0; y < y1 && y < a->outHeight; ++y)
		for (int x = x0; x < x1 && x < a->outWidth; ++x)
		{
			const float v = cover ? cover[(y - y0) * (x1 - x0 + 2) + x - x0] : Draw(o, &p, ((float)x + 0.5f) * stepX - (float)r.x, ((float)y + 0.5f) * stepY - (float)r.y, stepX, stepY);
			const int level = (int)(v * 255.0f + 0.5f);
			unsigned char *at = &a->out[y * a->outWidth + x];
			if (level > *at)
				*at = (unsigned char)(level > 255 ? 255 : level);
		}
	free(own.cover);
	free(cover);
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
			if (!IsLetter(c))
				continue;
			const Rect r = GlyphRect(glyph, a->width, a->height);
			const Outline *o = LargeOutline(a, glyph->letter);
			Placement p;
			if (!r.w || !o || !Place(a->pixels, a->width, r, o, slanted, &p))
				continue;
			AddInOrder(seen, count++, Difference(a->pixels, a->width, r, o, &p));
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
                   unsigned char *out, int outWidth, int outHeight, FontParallelFor parallelFor,
                   const unsigned char *file, unsigned fileSize)
{
	Atlas a = {pixels, width, height, out, outWidth, outHeight, file, fileSize, nullptr, nullptr, nullptr, 0};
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
	if (file)
		ReadFile(&a);
	parallelFor(TraceGlyph, &a, a.large->glyphCount);
	for (int i = 0; i < fontCount; ++i)
	{
		a.font = fonts[i];
		a.slanted = a.font == a.large ? 0 : MatchFont(&a, a.font);
		parallelFor(DrawGlyph, &a, a.font->glyphCount);
	}
	for (int i = 0; i < a.large->glyphCount; ++i)
	{
		free(a.outlines[i].cover);
		free(a.outlines[i].lines);
	}
	free(a.outlines);
	return true;
}
#endif
