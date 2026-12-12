// enhanced/gfx_vk/r_image.cpp: gfx_d3d/r_image.cpp's texture functions for the Vulkan renderer. A GfxImage's texture
// field holds the renderer's Image (vk_texture.h) where the Direct3D build keeps its shader resource view. Each
// function keeps the faithful one's bookkeeping (the GfxImage fields it writes, the memory counters) and replaces only
// the Direct3D work; the faithful versions are in src/gfx_d3d/r_image_create.cpp, r_image_upload_native.cpp and
// r_image_release.cpp.
#define T6_SOURCE "gfx_d3d/r_image.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "gfx_d3d/r_image_create.h"
#include "gfx_d3d/r_image_release.h"
#include "universal/dvar.h"
#include "enhanced/gfx_vk/vk_renderer.h"
#include <string.h>

extern const dvar_t *store_imageCreateDvar;
extern "C" {
extern unsigned store_imageTotalMemory[2];
extern unsigned store_imageLoadedBytes;
}

namespace {

gfxvk::Image *TextureOf(const GfxImage *image)
{
	gfxvk::Image *texture;
	memcpy(&texture, &image->texture, sizeof(texture));
	return texture;
}

void SetTexture(GfxImage *image, gfxvk::Image *texture)
{
	memcpy(&image->texture, &texture, sizeof(texture));
}

void Create(GfxImage *image, unsigned mapType, unsigned w, unsigned h, unsigned d, unsigned levels, unsigned flags,
	unsigned format, const void *data)
{
	// the faithful Create's bookkeeping: the size (16 bits each) and the type
	image->width = static_cast<unsigned short>(w);
	image->height = static_cast<unsigned short>(h);
	image->depth = static_cast<unsigned short>(d);
	image->mapType = static_cast<unsigned char>(mapType);
	gfxvk::EngineTextureDesc desc = {mapType, w, h, d, levels, flags, format};
	SetTexture(image, gfxvk::CreateEngineTexture(&gfxvk::g_renderer->textures, &desc,
		static_cast<const gfxvk::SubresourceData *>(data)));
}

}  // namespace

// Store_DescribeImage2D's target and multisample flags are honoured (vk_texture.cpp)
void Image_Create2DTexture_PC(GfxImage *image, unsigned w, unsigned h, unsigned levels, unsigned flags, unsigned fmt, const void *data)
{
	Create(image, gfxvk::ENGINE_MAP_2D, w & 0xFFFF, h & 0xFFFF, 1, levels, flags, fmt, data);
}

void Image_Create3DTexture_PC(GfxImage *image, unsigned w, unsigned h, unsigned d, unsigned levels, unsigned, unsigned fmt, const void *data)
{
	Create(image, gfxvk::ENGINE_MAP_3D, w & 0xFFFF, h & 0xFFFF, d & 0xFFFF, levels, 0, fmt, data);
}

void Image_CreateCubeTexture_PC(GfxImage *image, unsigned w, unsigned levels, unsigned fmt, const void *data)
{
	Create(image, gfxvk::ENGINE_MAP_CUBE, w & 0xFFFF, w & 0xFFFF, 1, levels, 0, fmt, data);
}

// The faithful upload maps the volume one slice at a time; here the whole mip goes up at once.
extern "C" void Store_ImageUploadVolume(GfxImage *image, unsigned format, unsigned mip, const unsigned char *pixels)
{
	gfxvk::UploadEngineTexture(&gfxvk::g_renderer->textures, TextureOf(image), format, 0, mip, pixels);
}

extern "C" void Store_ImageUploadData(GfxImage *image, unsigned format, int face, int mip, const unsigned char *pixels)
{
	if (image->mapType == gfxvk::ENGINE_MAP_3D)
	{
		Store_ImageUploadVolume(image, format, static_cast<unsigned>(mip), pixels);
		return;
	}
	gfxvk::UploadEngineTexture(&gfxvk::g_renderer->textures, TextureOf(image), format, static_cast<unsigned>(face),
		static_cast<unsigned>(mip), pixels);
}

void Image_Release(GfxImage *image)
{
	// the faithful release's accounting, field for field
	if (image->track > 1 && image->track != 4)
	{
		store_imageTotalMemory[0] -= static_cast<unsigned>(image->cardMemory.platform[0]);
		store_imageTotalMemory[1] -= static_cast<unsigned>(image->cardMemory.platform[1]);
	}
	gfxvk::Image *texture = TextureOf(image);
	if (texture != nullptr)
	{
		gfxvk::Renderer *renderer = gfxvk::g_renderer;
		gfxvk::ReleaseEngineTexture(&renderer->textures, texture, renderer->device.frameNumber);
		SetTexture(image, nullptr);
		memset(&image->cardMemory, 0, sizeof(image->cardMemory));
	}
	else if (!image->delayLoadPixels)
	{
		if (store_imageCreateDvar && store_imageCreateDvar->type != DVAR_TYPE_BOOL)
			(void)Dvar_GetBool(store_imageCreateDvar);
	}
	store_imageLoadedBytes -= image->loadedSize;
	image->loadedSize = 0;
	image->mapType = 0;
}
#endif
