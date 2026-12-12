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

void DestroyStagingLocked(TextureStore *store, StagingTexture *texture);

void GiveBack(TextureStore *store, Image *image)
{
	Image *const owner = image->owner;
	if (image->dynamic != 0 && image->dynamic <= DYNAMIC_TEXTURE_POOL_SIZE)
	{
		// its frames are over: so are its copies'
		DynamicTexture &dynamic = store->dynamic[image->dynamic - 1];
		if (dynamic.live && dynamic.image == image)
		{
			if (dynamic.pending >= 0)
				__atomic_sub_fetch(&store->dynamicPending, 1, __ATOMIC_ACQ_REL);
			for (StagingTexture *copy : dynamic.copies)
				DestroyStagingLocked(store, copy);
			memset(&dynamic, 0, sizeof(dynamic));
		}
		image->dynamic = 0;
	}
	DestroyImage(store->resources, image);
	store->freeImages[store->freeCount++] = static_cast<uint32_t>(image - store->images);
	// a view held its owner: the owner goes with its last reference (its frames are over, as this view's are)
	if (owner != nullptr && --owner->refs == 0)
		GiveBack(store, owner);
}

}  // namespace

uint32_t SupportedSamples(const Device *device, uint32_t wanted)
{
	const VkPhysicalDeviceLimits &limits = device->properties.limits;
	const VkSampleCountFlags counts = limits.framebufferColorSampleCounts & limits.framebufferDepthSampleCounts &
		limits.framebufferStencilSampleCounts & limits.sampledImageColorSampleCounts & limits.sampledImageDepthSampleCounts;
	for (uint32_t samples = 64; samples > 1; samples >>= 1)
		if (samples <= wanted && (counts & samples))
			return samples;
	return 1;
}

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
	for (StagingTexture &texture : store->staging)
		if (texture.live)
			DestroyBuffer(store->resources, &texture.buffer);
	// the views first, then the images they are views of
	for (int pass = 0; pass < 2; ++pass)
		for (uint32_t i = 0; i < TEXTURE_POOL_SIZE; ++i)
			if (store->images[i].handle != VK_NULL_HANDLE && (store->images[i].owner != nullptr) == (pass == 0))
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
	image->refs = 1;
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

Image *CreateStoreImage(TextureStore *store, const ImageDesc *desc)
{
	Lock lock(&store->lock);
	Image *image = TakeImage(store);
	if (image == nullptr)
		return nullptr;
	if (!CreateImage(store->resources, desc, image))
	{
		store->freeImages[store->freeCount++] = static_cast<uint32_t>(image - store->images);
		return nullptr;
	}
	image->refs = 1;
	return image;
}

Image *CreateEngineTextureView(TextureStore *store, Image *source, uint32_t dxgiFormat, uint32_t baseMip, uint32_t mips)
{
	if (source == nullptr)
		return nullptr;
	Image *const owner = source->owner != nullptr ? source->owner : source;
	FormatInfo info;
	if (!DescribeDxgiFormat(dxgiFormat, &info) || baseMip >= owner->desc.mips)
		return nullptr;
	if (mips == 0 || mips > owner->desc.mips - baseMip)
		mips = owner->desc.mips - baseMip;
	// a depth image is seen as its depth whichever member of its family names the view; a colour view takes the
	// image's format, or one of its family when the image is mutable (made from a *_TYPELESS format)
	VkFormat format = owner->format;
	if (info.depth != owner->info.depth)
		return nullptr;
	if (!owner->info.depth && info.format != owner->format)
	{
		if (!owner->info.typeless || info.bytesPerBlock != owner->info.bytesPerBlock || info.blockSize != owner->info.blockSize)
			return nullptr;
		format = info.format;
	}
	Lock lock(&store->lock);
	Image *image = TakeImage(store);
	if (image == nullptr)
		return nullptr;
	*image = *owner;
	image->memory = Allocation();
	image->targetView = VK_NULL_HANDLE;
	image->pending = false;
	image->owner = owner;
	image->info = info;
	image->desc.dxgiFormat = dxgiFormat;
	image->desc.mips = mips;
	image->baseMip = baseMip;
	const VkImageViewType type = owner->desc.type == IMAGE_CUBE ? VK_IMAGE_VIEW_TYPE_CUBE
		: owner->desc.type == IMAGE_3D ? VK_IMAGE_VIEW_TYPE_3D : VK_IMAGE_VIEW_TYPE_2D;
	const ImageViewDesc view = {type, format, owner->info.depth ? static_cast<VkImageAspectFlags>(VK_IMAGE_ASPECT_DEPTH_BIT)
		: static_cast<VkImageAspectFlags>(VK_IMAGE_ASPECT_COLOR_BIT), baseMip, mips, info.swizzle};
	image->format = format;
	image->view = CreateImageView(store->resources, owner, &view);
	if (image->view == VK_NULL_HANDLE)
	{
		memset(image, 0, sizeof(*image));
		store->freeImages[store->freeCount++] = static_cast<uint32_t>(image - store->images);
		return nullptr;
	}
	image->refs = 1;
	++owner->refs;
	return image;
}

void RetainEngineTexture(TextureStore *store, Image *image)
{
	if (image == nullptr)
		return;
	Lock lock(&store->lock);
	++image->refs;
}

void ReleaseEngineTexture(TextureStore *store, Image *image, uint32_t frame)
{
	if (image == nullptr)
		return;
	Lock lock(&store->lock);
	if (image->refs == 0)
	{
		// released more often than it was referenced: counted, and nothing is queued twice
		++store->overReleases;
		return;
	}
	if (--image->refs != 0)
		return;
	if (image->dynamic != 0 && image->dynamic <= DYNAMIC_TEXTURE_POOL_SIZE)
	{
		// nothing is copied into it after its last release: the frames it waits for are the ones that use it
		DynamicTexture &dynamic = store->dynamic[image->dynamic - 1];
		if (dynamic.live && dynamic.image == image && dynamic.pending >= 0)
		{
			dynamic.pending = -1;
			__atomic_sub_fetch(&store->dynamicPending, 1, __ATOMIC_ACQ_REL);
		}
	}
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
	for (StagingTexture &texture : store->staging)
		if (texture.live && texture.released && static_cast<int32_t>(finishedFrame - texture.releasedFrame) >= 0)
		{
			DestroyBuffer(store->resources, &texture.buffer);
			memset(&texture, 0, sizeof(texture));
		}
}

namespace {

// The store's lock held.
StagingTexture *MakeStagingTextureLocked(TextureStore *store, uint32_t width, uint32_t height, uint32_t depth, uint32_t dxgiFormat, bool readback)
{
	FormatInfo info;
	if (!DescribeDxgiFormat(dxgiFormat, &info) || info.blockSize != 1 || width == 0 || height == 0 || depth == 0)
		return nullptr;
	StagingTexture *texture = nullptr;
	for (StagingTexture &candidate : store->staging)
		if (!candidate.live)
		{
			texture = &candidate;
			break;
		}
	if (texture == nullptr)
		return nullptr;
	memset(texture, 0, sizeof(*texture));
	texture->width = width;
	texture->height = height;
	texture->depth = depth;
	texture->dxgiFormat = dxgiFormat;
	texture->rowPitch = width * info.bytesPerBlock;
	texture->depthPitch = texture->rowPitch * height;
	BufferDesc desc = {};
	desc.size = static_cast<VkDeviceSize>(texture->depthPitch) * depth;
	desc.kind = readback ? BUFFER_READBACK : BUFFER_STAGING;
	if (!CreateBuffer(store->resources, &desc, &texture->buffer))
		return nullptr;
	texture->readback = readback;
	texture->live = true;
	return texture;
}

StagingTexture *MakeStagingTexture(TextureStore *store, uint32_t width, uint32_t height, uint32_t depth, uint32_t dxgiFormat, bool readback)
{
	Lock lock(&store->lock);
	return MakeStagingTextureLocked(store, width, height, depth, dxgiFormat, readback);
}

void DestroyStagingLocked(TextureStore *store, StagingTexture *texture)
{
	if (texture == nullptr || !texture->live)
		return;
	DestroyBuffer(store->resources, &texture->buffer);
	memset(texture, 0, sizeof(*texture));
}

DynamicTexture *DynamicOf(TextureStore *store, const Image *image)
{
	if (image == nullptr || image->dynamic == 0 || image->dynamic > DYNAMIC_TEXTURE_POOL_SIZE)
		return nullptr;
	DynamicTexture *dynamic = &store->dynamic[image->dynamic - 1];
	return dynamic->live && dynamic->image == image ? dynamic : nullptr;
}

// A copy no frame still on the GPU may be copying from: never copied, or copied in a frame whose slot has been waited
// for since (frame F's slot is waited for before frame F + FRAME_SLOTS begins, which is before frame F + FRAME_SLOTS + 1
// is being recorded). Read from any thread: the frame count only grows.
bool CopyFree(const TextureStore *store, const DynamicTexture *dynamic, uint32_t i)
{
	if (!dynamic->copied[i])
		return true;
	const uint32_t frames = __atomic_load_n(&store->resources->device->frameNumber, __ATOMIC_ACQUIRE);
	return static_cast<int32_t>(frames - dynamic->copiedFrame[i]) > static_cast<int32_t>(FRAME_SLOTS);
}

}  // namespace

Image *CreateDynamicTexture(TextureStore *store, uint32_t width, uint32_t height, uint32_t dxgiFormat, const void *initial, uint32_t initialPitch)
{
	ImageDesc desc = {};
	desc.type = IMAGE_2D;
	desc.width = width;
	desc.height = height;
	desc.depth = 1;
	desc.mips = 1;
	desc.dxgiFormat = dxgiFormat;
	desc.samples = 1;
	desc.usage = IMAGE_SAMPLED;
	Image *image = CreateStoreImage(store, &desc);
	if (image == nullptr)
		return nullptr;
	{
		Lock lock(&store->lock);
		for (uint32_t i = 0; i < DYNAMIC_TEXTURE_POOL_SIZE; ++i)
		{
			DynamicTexture &dynamic = store->dynamic[i];
			if (dynamic.live)
				continue;
			memset(&dynamic, 0, sizeof(dynamic));
			dynamic.live = true;
			dynamic.image = image;
			dynamic.mapped = dynamic.pending = -1;
			image->dynamic = i + 1;
			break;
		}
	}
	if (image->dynamic == 0)
	{
		ReleaseEngineTexture(store, image, 0);
		return nullptr;
	}
	if (initial != nullptr)
	{
		void *data;
		uint32_t pitch;
		if (MapDynamicTexture(store, image, &data, &pitch))
		{
			const uint32_t rowBytes = pitch < initialPitch ? pitch : initialPitch;
			for (uint32_t row = 0; row < height; ++row)
				memcpy(static_cast<unsigned char *>(data) + size_t(row) * pitch, static_cast<const unsigned char *>(initial) + size_t(row) * initialPitch, rowBytes);
			UnmapDynamicTexture(store, image);
		}
	}
	return image;
}

bool IsDynamicTexture(const Image *image, uint32_t width, uint32_t height, uint32_t dxgiFormat)
{
	return image != nullptr && image->dynamic != 0 && image->desc.width == width && image->desc.height == height &&
		image->desc.dxgiFormat == dxgiFormat;
}

bool MapDynamicTexture(TextureStore *store, Image *image, void **data, uint32_t *rowPitch)
{
	Lock lock(&store->lock);
	DynamicTexture *dynamic = DynamicOf(store, image);
	if (dynamic == nullptr || dynamic->mapped >= 0)
		return false;
	int32_t chosen = -1;
	if (dynamic->pending >= 0)
	{
		// written again before the render thread copied it: the new contents replace the waiting ones
		chosen = dynamic->pending;
		dynamic->pending = -1;
		__atomic_sub_fetch(&store->dynamicPending, 1, __ATOMIC_ACQ_REL);
	}
	for (uint32_t i = 0; chosen < 0 && i < DYNAMIC_TEXTURE_COPIES; ++i)
		if (dynamic->copies[i] != nullptr && CopyFree(store, dynamic, i))
			chosen = static_cast<int32_t>(i);
	for (uint32_t i = 0; chosen < 0 && i < DYNAMIC_TEXTURE_COPIES; ++i)
		if (dynamic->copies[i] == nullptr)
		{
			dynamic->copies[i] = MakeStagingTextureLocked(store, image->desc.width, image->desc.height, 1, image->desc.dxgiFormat, false);
			if (dynamic->copies[i] == nullptr)
				return false;
			dynamic->copied[i] = false;
			chosen = static_cast<int32_t>(i);
		}
	if (chosen < 0)
		return false;  // every copy is still on its way through the GPU
	dynamic->mapped = chosen;
	*data = dynamic->copies[chosen]->buffer.memory.mapped;
	*rowPitch = dynamic->copies[chosen]->rowPitch;
	return true;
}

void UnmapDynamicTexture(TextureStore *store, Image *image)
{
	Lock lock(&store->lock);
	DynamicTexture *dynamic = DynamicOf(store, image);
	if (dynamic == nullptr || dynamic->mapped < 0)
		return;
	dynamic->pending = dynamic->mapped;
	dynamic->mapped = -1;
	__atomic_add_fetch(&store->dynamicPending, 1, __ATOMIC_ACQ_REL);
}

uint32_t TakeDynamicUploads(TextureStore *store, DynamicUpload *uploads, uint32_t capacity)
{
	if (__atomic_load_n(&store->dynamicPending, __ATOMIC_ACQUIRE) == 0)
		return 0;
	Lock lock(&store->lock);
	const uint32_t frame = store->resources->device->frameNumber;
	uint32_t count = 0;
	for (DynamicTexture &dynamic : store->dynamic)
	{
		if (!dynamic.live || dynamic.pending < 0 || count == capacity)
			continue;
		uploads[count].image = dynamic.image;
		uploads[count].source = dynamic.copies[dynamic.pending];
		++count;
		dynamic.copied[dynamic.pending] = true;
		dynamic.copiedFrame[dynamic.pending] = frame;
		dynamic.pending = -1;
		__atomic_sub_fetch(&store->dynamicPending, 1, __ATOMIC_ACQ_REL);
	}
	return count;
}

StagingTexture *CreateStagingTexture(TextureStore *store, uint32_t width, uint32_t height, uint32_t depth, uint32_t dxgiFormat)
{
	return MakeStagingTexture(store, width, height, depth, dxgiFormat, false);
}

StagingTexture *CreateReadbackTexture(TextureStore *store, uint32_t width, uint32_t height, uint32_t dxgiFormat)
{
	return MakeStagingTexture(store, width, height, 1, dxgiFormat, true);
}

void ReleaseStagingTexture(TextureStore *store, StagingTexture *texture, uint32_t frame)
{
	if (texture == nullptr)
		return;
	Lock lock(&store->lock);
	if (!texture->live || texture->released)
		return;
	texture->released = true;
	texture->releasedFrame = frame;
}

uint32_t LiveTextureCount(const TextureStore *store)
{
	return TEXTURE_POOL_SIZE - store->freeCount;
}

}  // namespace gfxvk
#endif  // T6_VULKAN
