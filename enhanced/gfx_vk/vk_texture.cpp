// enhanced/gfx_vk/vk_texture.cpp: the engine's textures (vk_texture.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_texture.h"

#include <string.h>

namespace gfxvk {
namespace {

struct Lock
{
	volatile int *flag;
	explicit Lock(volatile int *f) : flag(f)
	{
		while (__atomic_exchange_n(flag, 1, __ATOMIC_ACQUIRE) != 0)
		{
			while (__atomic_load_n(flag, __ATOMIC_RELAXED) != 0)
			{
			}
		}
	}
	~Lock() { __atomic_store_n(flag, 0, __ATOMIC_RELEASE); }
};

uint32_t FullMipCount(uint32_t width, uint32_t height, uint32_t depth)
{
	uint32_t largest = width > height ? width : height;
	largest = largest > depth ? largest : depth;
	uint32_t mips = 1;
	while (largest > 1)
	{
		largest >>= 1;
		++mips;
	}
	return mips;
}

// The formats Store_ImageUploadData's row-pitch switch handles (the others leave it without uploading).
bool EngineUploads(uint32_t format)
{
	switch (format)
	{
	case 10: case 11: case 28: case 35: case 41: case 65: case 71: case 74: case 77: case 85:
		return true;
	default:
		return false;
	}
}

Image *TakeImage(TextureStore *store)
{
	if (store->freeCount == 0)
		return nullptr;
	return &store->images[store->freeImages[--store->freeCount]];
}

void GiveBack(TextureStore *store, Image *image)
{
	DestroyImage(store->resources, image);
	store->freeImages[store->freeCount++] = static_cast<uint32_t>(image - store->images);
}

}  // namespace

void InitTextureStore(TextureStore *store, Resources *resources, uint32_t msaaSamples)
{
	memset(store, 0, sizeof(*store));
	store->resources = resources;
	store->msaaSamples = msaaSamples != 0 ? msaaSamples : 1;
	for (uint32_t i = 0; i < TEXTURE_POOL_SIZE; ++i)
		store->freeImages[i] = TEXTURE_POOL_SIZE - 1 - i;
	store->freeCount = TEXTURE_POOL_SIZE;
}

void DestroyTextureStore(TextureStore *store)
{
	if (store->resources == nullptr)
		return;
	Lock lock(&store->lock);
	FlushUploads(store->resources);
	for (uint32_t i = 0; i < TEXTURE_POOL_SIZE; ++i)
		if (store->images[i].handle != VK_NULL_HANDLE)
			DestroyImage(store->resources, &store->images[i]);
	store->resources = nullptr;
}

bool DescribeEngineTexture(const EngineTextureDesc *engine, uint32_t msaaSamples, ImageDesc *desc)
{
	memset(desc, 0, sizeof(*desc));
	desc->width = engine->width & 0xFFFF;
	desc->height = engine->height & 0xFFFF;
	desc->depth = 1;
	desc->samples = 1;
	desc->dxgiFormat = engine->format;
	desc->usage = IMAGE_SAMPLED;
	switch (engine->mapType)
	{
	case ENGINE_MAP_2D:
	{
		desc->type = IMAGE_2D;
		// Store_DescribeImage2D: a target binds as a depth-stencil for the depth formats (20, 40, 45, whose resource
		// is the typeless family member) and as a render target otherwise; multisampled only with the flag and more
		// than one sample
		if (engine->flags & ENGINE_IMAGE_TARGET)
		{
			const bool depth = engine->format == 20 || engine->format == 40 || engine->format == 45;
			desc->usage |= depth ? IMAGE_DEPTH_TARGET : IMAGE_COLOR_TARGET;
		}
		if ((engine->flags & ENGINE_IMAGE_MULTISAMPLE) && msaaSamples > 1)
			desc->samples = msaaSamples;
		break;
	}
	case ENGINE_MAP_3D:
		desc->type = IMAGE_3D;
		desc->depth = engine->depth & 0xFFFF;
		break;
	case ENGINE_MAP_CUBE:
		desc->type = IMAGE_CUBE;
		desc->height = desc->width;  // Store_DescribeImageCube takes one size
		break;
	default:
		return false;
	}
	if (desc->width == 0 || desc->height == 0 || desc->depth == 0)
		return false;
	desc->mips = engine->levels != 0 ? engine->levels : FullMipCount(desc->width, desc->height, desc->depth);
	if (desc->samples > 1)
		desc->mips = 1;
	return true;
}

Image *CreateEngineTexture(TextureStore *store, const EngineTextureDesc *engine, const SubresourceData *initial)
{
	ImageDesc desc;
	if (!DescribeEngineTexture(engine, store->msaaSamples, &desc))
		return nullptr;
	Lock lock(&store->lock);
	Image *image = TakeImage(store);
	if (image == nullptr)
		return nullptr;
	if (!CreateImage(store->resources, &desc, image))
	{
		store->freeImages[store->freeCount++] = static_cast<uint32_t>(image - store->images);
		return nullptr;
	}
	if (initial != nullptr)
	{
		// D3D11's initial data: one entry per subresource, every mip of the first layer, then the next layer's
		for (uint32_t layer = 0; layer < image->layers; ++layer)
		{
			for (uint32_t mip = 0; mip < image->desc.mips; ++mip)
			{
				const SubresourceData &data = initial[layer * image->desc.mips + mip];
				if (!UploadImage(store->resources, image, mip, layer, data.data, data.rowPitch, data.slicePitch))
				{
					GiveBack(store, image);
					return nullptr;
				}
			}
		}
	}
	return image;
}

bool UploadEngineTexture(TextureStore *store, Image *image, uint32_t format, uint32_t face, uint32_t mip, const void *pixels)
{
	if (!EngineUploads(format) || image == nullptr || mip >= image->desc.mips)
		return false;
	uint32_t rowBytes, rows, slices;
	SubresourceSize(image, mip, &rowBytes, &rows, &slices);
	Lock lock(&store->lock);
	// tightly packed rows; a volume's slices one after another
	return UploadImage(store->resources, image, mip, image->desc.type == IMAGE_3D ? 0 : face, pixels, rowBytes, rowBytes * rows);
}

bool FlushEngineTextures(TextureStore *store)
{
	Lock lock(&store->lock);
	return FlushUploads(store->resources);
}

void ReleaseEngineTexture(TextureStore *store, Image *image, uint32_t frame)
{
	if (image == nullptr)
		return;
	Lock lock(&store->lock);
	if (store->releasedCount == TEXTURE_RELEASE_QUEUE)
	{
		// the queue is full: wait for the GPU and empty it (a level unloading thousands of images at once)
		store->resources->device->vk.DeviceWaitIdle(store->resources->device->handle);
		for (uint32_t i = 0; i < store->releasedCount; ++i)
			GiveBack(store, store->released[i].image);
		store->releasedCount = 0;
	}
	store->released[store->releasedCount].image = image;
	store->released[store->releasedCount].frame = frame;
	++store->releasedCount;
}

void CollectReleasedTextures(TextureStore *store, uint32_t finishedFrame)
{
	Lock lock(&store->lock);
	uint32_t kept = 0;
	for (uint32_t i = 0; i < store->releasedCount; ++i)
	{
		// frame numbers wrap: compare by difference
		if (static_cast<int32_t>(finishedFrame - store->released[i].frame) >= 0)
			GiveBack(store, store->released[i].image);
		else
			store->released[kept++] = store->released[i];
	}
	store->releasedCount = kept;
}

uint32_t LiveTextureCount(const TextureStore *store)
{
	return TEXTURE_POOL_SIZE - store->freeCount;
}

}  // namespace gfxvk
#endif  // T6_VULKAN
