// enhanced/gfx_vk/vk_target.cpp: the views the engine draws into (vk_target.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_target.h"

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

TargetView *TakeView(TargetStore *store)
{
	if (store->freeCount == 0)
		return nullptr;
	TargetView *view = &store->views[store->freeViews[--store->freeCount]];
	memset(view, 0, sizeof(*view));
	view->live = true;
	return view;
}

// Destroys the view and gives back its reference to the image, in frame `frame` (the image's own frames are over by
// then: the view was its last user unless the engine holds it elsewhere).
void GiveBack(TargetStore *store, TargetView *view, uint32_t frame)
{
	if (view->view != VK_NULL_HANDLE)
	{
		const Device *device = store->textures->resources->device;
		device->vk.DestroyImageView(device->handle, view->view, nullptr);
	}
	Image *const image = view->image;
	memset(view, 0, sizeof(*view));
	store->freeViews[store->freeCount++] = static_cast<uint32_t>(view - store->views);
	if (image != nullptr)
		ReleaseEngineTexture(store->textures, image, frame);
}

uint32_t MipSize(uint32_t size, uint32_t mip)
{
	size >>= mip;
	return size != 0 ? size : 1;
}

}  // namespace

void InitTargetStore(TargetStore *store, TextureStore *textures)
{
	memset(store, 0, sizeof(*store));
	store->textures = textures;
	for (uint32_t i = 0; i < TARGET_POOL_SIZE; ++i)
		store->freeViews[i] = TARGET_POOL_SIZE - 1 - i;
	store->freeCount = TARGET_POOL_SIZE;
}

void DestroyTargetStore(TargetStore *store)
{
	if (store->textures == nullptr)
		return;
	Lock lock(&store->lock);
	for (uint32_t i = 0; i < TARGET_POOL_SIZE; ++i)
	{
		TargetView *view = &store->views[i];
		if (view->live)
			GiveBack(store, view, 0);
	}
	store->releasedCount = 0;
	store->textures = nullptr;
}

TargetView *CreateTargetView(TargetStore *store, Image *image, uint32_t dxgiFormat, uint32_t mip)
{
	if (image == nullptr)
		return nullptr;
	Image *const owner = image->owner != nullptr ? image->owner : image;
	FormatInfo info;
	if (!DescribeDxgiFormat(dxgiFormat, &info) || mip >= owner->desc.mips || info.depth != owner->info.depth)
		return nullptr;
	if (!(owner->desc.usage & (info.depth ? IMAGE_DEPTH_TARGET : IMAGE_COLOR_TARGET)))
		return nullptr;
	// a depth view is the image's depth format with its stencil; a colour view the image's format, or one of its
	// family when the image is mutable
	VkFormat format = owner->format;
	if (!info.depth && info.format != owner->format)
	{
		if (!owner->info.typeless || info.bytesPerBlock != owner->info.bytesPerBlock || info.blockSize != owner->info.blockSize)
			return nullptr;
		format = info.format;
	}
	ImageViewDesc desc = {};
	desc.type = owner->layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D;
	desc.format = format;
	desc.aspect = owner->aspect;
	desc.baseMip = mip;
	desc.mips = 1;
	desc.swizzle = SWIZZLE_IDENTITY;
	const VkImageView handle = CreateImageView(store->textures->resources, owner, &desc);
	if (handle == VK_NULL_HANDLE)
		return nullptr;
	TargetView *view;
	{
		Lock lock(&store->lock);
		view = TakeView(store);
		if (view != nullptr)
		{
			view->refs = 1;
			view->kind = info.depth ? TARGET_DEPTH : TARGET_COLOR;
			view->image = owner;
			view->view = handle;
			view->format = format;
			view->dxgiFormat = dxgiFormat;
			view->aspect = owner->aspect;
			view->mip = mip;
			view->width = MipSize(owner->desc.width, mip);
			view->height = MipSize(owner->desc.height, mip);
			view->samples = owner->desc.samples;
		}
	}
	if (view == nullptr)
	{
		const Device *device = store->textures->resources->device;
		device->vk.DestroyImageView(device->handle, handle, nullptr);
		return nullptr;
	}
	RetainEngineTexture(store->textures, owner);
	return view;
}

TargetView *CreateBackBufferView(TargetStore *store, uint32_t width, uint32_t height, VkFormat format)
{
	Lock lock(&store->lock);
	TargetView *view = TakeView(store);
	if (view == nullptr)
		return nullptr;
	view->refs = 1;
	view->kind = TARGET_BACK_BUFFER;
	view->format = format;
	view->dxgiFormat = 28;  // the swap chain's R8G8B8A8_UNORM (R_SetupSwapChainDesc)
	view->aspect = VK_IMAGE_ASPECT_COLOR_BIT;
	view->width = width != 0 ? width : 1;
	view->height = height != 0 ? height : 1;
	view->samples = 1;
	return view;
}

void RetainTargetView(TargetStore *store, TargetView *view)
{
	if (view == nullptr)
		return;
	Lock lock(&store->lock);
	++view->refs;
}

void ReleaseTargetView(TargetStore *store, TargetView *view, uint32_t frame)
{
	if (view == nullptr)
		return;
	TargetView *destroyNow = nullptr;
	uint32_t destroyFrame = 0;
	{
		Lock lock(&store->lock);
		if (view->refs == 0)
		{
			++store->overReleases;
			return;
		}
		if (--view->refs != 0)
			return;
		if (store->releasedCount == TARGET_RELEASE_QUEUE)
		{
			// the queue is full: wait for the GPU, then this one can go now
			store->textures->resources->device->vk.DeviceWaitIdle(store->textures->resources->device->handle);
			destroyNow = view;
			destroyFrame = frame;
		}
		else
		{
			store->released[store->releasedCount].view = view;
			store->released[store->releasedCount].frame = frame;
			++store->releasedCount;
		}
		if (destroyNow != nullptr)
			GiveBack(store, destroyNow, destroyFrame);
	}
}

void CollectReleasedTargets(TargetStore *store, uint32_t finishedFrame)
{
	Lock lock(&store->lock);
	uint32_t kept = 0;
	for (uint32_t i = 0; i < store->releasedCount; ++i)
	{
		// frame numbers wrap: compare by difference
		if (static_cast<int32_t>(finishedFrame - store->released[i].frame) >= 0)
			GiveBack(store, store->released[i].view, finishedFrame);
		else
			store->released[kept++] = store->released[i];
	}
	store->releasedCount = kept;
}

uint32_t LiveTargetCount(const TargetStore *store)
{
	return TARGET_POOL_SIZE - store->freeCount;
}

}  // namespace gfxvk
#endif  // T6_VULKAN
