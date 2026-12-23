// gfx_d3d/r_font.cpp, enhanced (P0120, B0206; Store MP and ZM, both renderers): text as sharp as the screen.
//
// The game ships its fonts at one size, for 720 lines, in one texture. Its pixels are kept as it loads
// (Store_ImageSetup), and before the next frame (SCR_UpdateScreen, R_UpdateFontAtlas) the texture is made again from the
// typeface's outlines, from its own font file if this computer has it (typeface_win32.cpp, P0121) and from the glyphs
// themselves if not (font_outlines.cpp), at twice the size the screen shows it at. The texture coordinates stay, so
// nothing that measures or draws text changes. Its second mip is the screen's own size, which the sampler picks for text
// at its normal size; text drawn larger has the first to draw from, and smaller text the smaller ones.
#ifdef T6_STORE
#define T6_SOURCE "gfx_d3d/r_font.cpp"
#include "enhanced/font_file.h"
#include "enhanced/font_outlines.h"
#include "enhanced/icon_originals.h"
#include "enhanced/vector_art.h"
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_font.h"
#include "gfx_d3d/r_image_create.h"
#include "gfx_d3d/r_image_memory.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/r_store_local.h"
#include "qcommon/threads.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

extern const dvar_t *store_imageCreateDvar;
void R_SyncRenderThread();
bool Sys_IsMainThread();

namespace {
const int MAX_ATLAS_FONTS = 16, MAX_LEVELS = 16, HELPERS = 7, MAX_SIDE = 8192, MOST_ART_SCALE = 8;
const unsigned FORMAT_A8 = 65;       // DXGI_FORMAT_A8_UNORM
const unsigned FORMAT_RGBA8 = 28;    // DXGI_FORMAT_R8G8B8A8_UNORM
const unsigned IMAGE_ONE_LEVEL = 2, IMAGE_CUBE = 4, IMAGE_3D = 8;  // Store_ImageSetup's flags
const int ASSET_FONT = 20;
const int ASSET_IMAGE = 8;

struct SubresourceData  // D3D11_SUBRESOURCE_DATA
{
	const void *pixels;
	unsigned rowPitch, slicePitch;
};

struct FontAtlas
{
	GfxImage *image;  // the asset, once a font names it (the image is loaded into a copy of it)
	unsigned flags;
	int width, height;      // as the game has it
	unsigned char *pixels;
	const Font_s *fonts[MAX_ATLAS_FONTS];
	int fontCount;
	int drawnFonts, drawnLines;  // what the texture was made for; 0: the game's own
};
FontAtlas s_atlas;

struct ParallelJob
{
	void (*job)(void *data, int index);
	void *data;
	int count;
	volatile long next;
};

void RunJobs(ParallelJob *work)
{
	for (long i; (i = _InterlockedIncrement(&work->next) - 1) < work->count;)
		work->job(work->data, (int)i);
}

DWORD WINAPI JobThread(void *data)
{
	RunJobs((ParallelJob *)data);
	return 0;
}

void ParallelFor(void (*job)(void *data, int index), void *data, int count)
{
	ParallelJob work = {job, data, count, 0};
	HANDLE threads[HELPERS];
	int started = 0;
	while (started < HELPERS)
	{
		threads[started] = CreateThread(nullptr, 0, JobThread, &work, 0, nullptr);
		if (!threads[started])
			break;
		++started;
	}
	RunJobs(&work);
	for (int i = 0; i < started; ++i)
	{
		WaitForSingleObject(threads[i], INFINITE);
		CloseHandle(threads[i]);
	}
}

bool IsFontImage(const GfxImage *image)
{
	return image->name && !I_strncmp(image->name, "gamefonts", 9);
}

GfxImage *FontImage(const Font_s *font)
{
	return font->material && font->material->textureCount ? font->material->textureTable[0].image : nullptr;
}

// Half of a level (w x h, `channels` bytes a texel), each texel the average of the four it stands for. Colours count by
// their alpha, so the colour under an empty texel doesn't show at an edge.
void HalveLevel(const unsigned char *from, int w, int h, int channels, unsigned char *to)
{
	const int hw = w > 1 ? w / 2 : 1, hh = h > 1 ? h / 2 : 1;
	for (int y = 0; y < hh; ++y)
	{
		const int y0 = h > 1 ? 2 * y : 0, y1 = h > 1 ? 2 * y + 1 : 0;
		for (int x = 0; x < hw; ++x)
		{
			const int x0 = w > 1 ? 2 * x : 0, x1 = w > 1 ? 2 * x + 1 : 0;
			const unsigned char *const t[4] = {from + (y0 * w + x0) * channels, from + (y0 * w + x1) * channels,
			                                   from + (y1 * w + x0) * channels, from + (y1 * w + x1) * channels};
			unsigned char *const out = to + (y * hw + x) * channels;
			const int last = channels - 1, alpha = t[0][last] + t[1][last] + t[2][last] + t[3][last];
			out[last] = (unsigned char)((alpha + 2) >> 2);
			for (int c = 0; c < last; ++c)
				out[c] = (unsigned char)(alpha ? (t[0][c] * t[0][last] + t[1][c] * t[1][last] + t[2][c] * t[2][last] +
				                                  t[3][c] * t[3][last] + alpha / 2) / alpha
				                               : (t[0][c] + t[1][c] + t[2][c] + t[3][c] + 2) >> 2);
		}
	}
}

// The mips of `pixels` (w x h, `channels` bytes a texel) after it in the same memory, and each one's place in `data`
int FillLevels(unsigned char *pixels, int w, int h, int channels, SubresourceData *data)
{
	unsigned char *level = pixels;
	for (int levels = 1;; ++levels)
	{
		data[levels - 1].pixels = level;
		data[levels - 1].rowPitch = (unsigned)(w * channels);
		data[levels - 1].slicePitch = (unsigned)(w * h * channels);
		if (w == 1 && h == 1)
			return levels;
		unsigned char *const next = level + (__SIZE_TYPE__)w * (__SIZE_TYPE__)h * (__SIZE_TYPE__)channels;
		HalveLevel(level, w, h, channels, next);
		level = next;
		w = w > 1 ? w / 2 : 1;
		h = h > 1 ? h / 2 : 1;
	}
}

// A level's texels and those of all below it
__SIZE_TYPE__ LevelTexels(int w, int h)
{
	__SIZE_TYPE__ texels = 0;
	for (;; w = w > 1 ? w / 2 : 1, h = h > 1 ? h / 2 : 1)
	{
		texels += (__SIZE_TYPE__)w * (__SIZE_TYPE__)h;
		if (w == 1 && h == 1)
			return texels;
	}
}

// An image's texture from RGBA pixels, which every level is added to; the image keeps the size the game knows it by
void MakeTexture(GfxImage *image, int w, int h, unsigned flags, unsigned char *pixels, int wide, int high)
{
	SubresourceData data[MAX_LEVELS];
	FillLevels(pixels, wide, high, 4, data);
	const unsigned all = flags & ~IMAGE_ONE_LEVEL;
	Image_Create2DTexture_PC(image, (unsigned)wide, (unsigned)high, 0, all, FORMAT_RGBA8, data);
	Store_ImageTrackMemory(image, all, FORMAT_RGBA8, wide, high, 1);
	image->width = (unsigned short)w;
	image->height = (unsigned short)h;
}

// A HUD icon's larger picture (icon_originals.cpp, P0123), kept when it loads for the small one's texture
struct Icon
{
	unsigned char *pixels;  // with room for every level
	int width, height;
	unsigned flags;         // the small image's
	bool waiting;           // the small one loaded first: its texture is changed once both are here
};
Icon s_icons[ICON_COUNT];
bool s_iconsWaiting;

bool KeepIcon(int icon, int w, int h, unsigned format, const SubresourceData *top)
{
	Icon *const i = &s_icons[icon];
	unsigned char *const pixels = (unsigned char *)malloc(4 * LevelTexels(w, h));
	if (!pixels || !DecodeBlocks((const unsigned char *)top->pixels, top->rowPitch, w, h, format, pixels))
	{
		free(pixels);
		return false;
	}
	free(i->pixels);
	i->pixels = pixels;
	i->width = w;
	i->height = h;
	s_iconsWaiting |= i->waiting;
	return true;
}

// On the main thread, between frames
void UpdateIcons()
{
	s_iconsWaiting = false;
	for (int k = 0; k < ICON_COUNT; ++k)
	{
		Icon *const i = &s_icons[k];
		if (!i->waiting || !i->pixels)
			continue;
		GfxImage *const image = (GfxImage *)DB_FindXAssetHeader(ASSET_IMAGE, SmallIconName(k), false, -1);
		i->waiting = false;
		if (!image || !image->texture.basemap || IconNamed(image->name, false) != k)
			continue;
		const int w = image->width, h = image->height;
		R_SyncRenderThread();
		Image_Release(image);
		MakeTexture(image, w, h, i->flags, i->pixels, i->width, i->height);
	}
}

// A HUD picture (art/hud, P0122) drawn from its shapes for the screen, in place of the game's: about twice as large as
// on the screen, as the letters are. The game was drawn for 720 lines, so that is twice the lines over 720.
bool MakeArt(GfxImage *image, int w, int h, unsigned flags)
{
	const ArtPicture *const art = FindArt(image->name);
	if (!art || art->width != w || art->height != h)
		return false;
	int scale = (2 * (int)vidConfig.displayHeight + 719) / 720;
	scale = scale < 2 ? 2 : scale > MOST_ART_SCALE ? MOST_ART_SCALE : scale;
	unsigned char *const pixels = (unsigned char *)malloc(4 * LevelTexels(w * scale, h * scale));
	unsigned fileSize = 0;
	unsigned char *const file = pixels && ArtHasLetters(art) ? ReadTypefaceFile(&fileSize) : nullptr;
	const bool made = pixels && DrawArt(art, scale, pixels, file, fileSize);
	free(file);
	if (made)
		MakeTexture(image, w, h, flags, pixels, w * scale, h * scale);
	free(pixels);
	return made;
}

// The atlas for a screen of `lines` lines, in place of the image's texture. The render thread is idle.
void MakeAtlas(int lines)
{
	FontAtlas *const a = &s_atlas;
	int height = 2 * ((a->height * lines + 360) / 720);
	if (height > MAX_SIDE)
		height = MAX_SIDE;
	const int width = 2 * ((a->width * height / a->height + 1) / 2);
	unsigned char *const pixels = (unsigned char *)malloc(LevelTexels(width, height));
	if (!pixels)
		return;
	unsigned fileSize;
	unsigned char *const file = ReadTypefaceFile(&fileSize);
	const bool drawn = DrawFontAtlas(a->pixels, a->width, a->height, a->fonts, a->fontCount, pixels, width, height, ParallelFor,
	                                 file, fileSize);
	free(file);
	if (drawn)
	{
		SubresourceData data[MAX_LEVELS];
		FillLevels(pixels, width, height, 1, data);
		Image_Release(a->image);
		const unsigned flags = a->flags & ~IMAGE_ONE_LEVEL;
		Image_Create2DTexture_PC(a->image, (unsigned)width, (unsigned)height, 0, flags, FORMAT_A8, data);
		Store_ImageTrackMemory(a->image, flags, FORMAT_A8, width, height, 1);
		// the image keeps the size the game knows it by
		a->image->width = (unsigned short)a->width;
		a->image->height = (unsigned short)a->height;
	}
	free(pixels);
}
}

// src: Store MP 1407776A0, ZM 1407751E0 Store_ImageSetup: the same, but a HUD picture is drawn
// from its shapes (P0122), a small HUD icon is made from its larger original
// and that one gets smaller levels (P0123), and the font texture's pixels are kept.
extern "C" void Store_ImageSetup(GfxImage *image, int w, int h, int d, unsigned flags, unsigned fmt, void *data)
{
	image->width = (unsigned short)w;
	image->height = (unsigned short)h;
	image->depth = (unsigned short)d;
	if (!Dvar_GetBool(store_imageCreateDvar))
		return;
	if (data && !(flags & (IMAGE_CUBE | IMAGE_3D)))
	{
		if (MakeArt(image, w, h, flags))
			return;
		const int small = IconNamed(image->name, false), large = IconNamed(image->name, true);
		if (large >= 0 && KeepIcon(large, w, h, fmt, (const SubresourceData *)data))
		{
			MakeTexture(image, w, h, flags, s_icons[large].pixels, w, h);
			return;
		}
		if (small >= 0)
		{
			Icon *const icon = &s_icons[small];
			icon->flags = flags;
			icon->waiting = !icon->pixels;
			if (icon->pixels)
			{
				MakeTexture(image, w, h, flags, icon->pixels, icon->width, icon->height);
				return;
			}
		}
	}
	const unsigned levels = (flags >> 1) & 1;
	if (flags & 4)
		Image_CreateCubeTexture_PC(image, w & 0xFFFF, levels, fmt, data);
	else if (flags & 8)
		Image_Create3DTexture_PC(image, w & 0xFFFF, h & 0xFFFF, d & 0xFFFF, levels, 0, fmt, data);
	else
		Image_Create2DTexture_PC(image, w & 0xFFFF, h & 0xFFFF, levels, flags, fmt, data);
	Store_ImageTrackMemory(image, flags, fmt, w, h, d);
	if (!data || fmt != FORMAT_A8 || (flags & (IMAGE_CUBE | IMAGE_3D)) || !IsFontImage(image))
		return;
	const SubresourceData *const top = (const SubresourceData *)data;
	unsigned char *const pixels = (unsigned char *)malloc((__SIZE_TYPE__)w * (__SIZE_TYPE__)h);
	if (!pixels)
		return;
	for (int y = 0; y < h; ++y)
		memcpy(pixels + y * w, (const unsigned char *)top->pixels + (__SIZE_TYPE__)y * top->rowPitch, (__SIZE_TYPE__)w);
	free(s_atlas.pixels);
	memset(&s_atlas, 0, sizeof(s_atlas));
	s_atlas.flags = flags;
	s_atlas.width = w;
	s_atlas.height = h;
	s_atlas.pixels = pixels;
}

// src: Store MP 14071A780, ZM 140718330 R_RegisterFont: the same, and the font is remembered for its texture.
Font_s *R_RegisterFont(const char *name, int imageTrack)
{
	Font_s *const font = (Font_s *)DB_FindXAssetHeader(ASSET_FONT, name, true, -1);
	GfxImage *const image = font ? FontImage(font) : nullptr;
	if (!image || !s_atlas.pixels || !IsFontImage(image) || (s_atlas.image && s_atlas.image != image))
		return font;
	s_atlas.image = image;
	for (int i = 0; i < s_atlas.fontCount; ++i)
		if (s_atlas.fonts[i] == font)
			return font;
	if (s_atlas.fontCount < MAX_ATLAS_FONTS)
		s_atlas.fonts[s_atlas.fontCount++] = font;
	return font;
}

// Before a frame, on the main thread: icons whose larger picture came after them, and the font texture made for the fonts in use and the screen's size.
void R_UpdateFontAtlas()
{
	if (s_iconsWaiting && Sys_IsMainThread())
		UpdateIcons();
	const int lines = (int)vidConfig.displayHeight;
	if (!s_atlas.image || !s_atlas.fontCount || lines <= 0 ||
	    (s_atlas.drawnFonts == s_atlas.fontCount && s_atlas.drawnLines == lines) || !Sys_IsMainThread())
		return;
	s_atlas.drawnFonts = s_atlas.fontCount;
	s_atlas.drawnLines = lines;
	if (!s_atlas.image->texture.basemap)
		return;
	R_SyncRenderThread();
	MakeAtlas(lines);
}
#endif
