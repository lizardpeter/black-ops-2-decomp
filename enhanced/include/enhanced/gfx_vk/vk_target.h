// enhanced/include/enhanced/gfx_vk/vk_target.h: the views the engine draws into. Where the Direct3D build keeps a render
// target view or a depth-stencil view (StoreRenderTarget's colorView and depthView, dx.windows' view), the Vulkan build
// keeps a TargetView: one mip of an image (vk_texture.h) as an attachment, in the format the view description named.
// The back buffer's view names no image: it is whichever swapchain image the frame acquired.
//
// Views are counted as COM objects are (the engine shares them between target slots with AddRef) and hold a reference
// to their image, as a Direct3D view holds its resource. A view goes once its last reference is released and the frame
// it was released in has finished. Freestanding, like the rest of the renderer.
#pragma once
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_texture.h"

namespace gfxvk {

enum : uint32_t { TARGET_POOL_SIZE = 512, TARGET_RELEASE_QUEUE = 512 };

enum TargetKind : uint32_t
{
	TARGET_COLOR,
	TARGET_DEPTH,
	TARGET_BACK_BUFFER,  // the swapchain image the frame acquired
};

struct TargetView
{
	bool live;               // taken from the pool (still alive, or released and waiting for its frame)
	uint32_t refs;
	TargetKind kind;
	Image *image;            // null for the back buffer
	VkImageView view;        // null for the back buffer
	VkFormat format;
	uint32_t dxgiFormat;     // the view description's format
	VkImageAspectFlags aspect;
	uint32_t mip;
	uint32_t width, height;  // the mip's size
	uint32_t samples;
};

struct ReleasedTarget
{
	TargetView *view;
	uint32_t frame;
};

struct TargetStore
{
	TextureStore *textures;
	volatile int lock;
	TargetView views[TARGET_POOL_SIZE];
	uint32_t freeViews[TARGET_POOL_SIZE];
	uint32_t freeCount;
	ReleasedTarget released[TARGET_RELEASE_QUEUE];
	uint32_t releasedCount;
	uint32_t overReleases;  // releases of a view with no reference left (an engine bug; nothing is freed twice)
};

void InitTargetStore(TargetStore *store, TextureStore *textures);
// The GPU must be idle: destroys every view still alive and gives their images' references back.
void DestroyTargetStore(TargetStore *store);

// CreateRenderTargetView / CreateDepthStencilView: mip `mip` of `image` (or of the image `image` is a view of) in
// `dxgiFormat`, which must be of the image's family; a depth view of a depth image, a colour view of a colour target.
// One reference; it takes one on the image. Null when the image can't be drawn into that way.
TargetView *CreateTargetView(TargetStore *store, Image *image, uint32_t dxgiFormat, uint32_t mip);
// The back buffer's render target view (IDXGISwapChain::GetBuffer and CreateRenderTargetView).
TargetView *CreateBackBufferView(TargetStore *store, uint32_t width, uint32_t height, VkFormat format);
void RetainTargetView(TargetStore *store, TargetView *view);
void ReleaseTargetView(TargetStore *store, TargetView *view, uint32_t frame);
// Destroys the views released in frames up to and including `finishedFrame` (and releases their images in that frame).
void CollectReleasedTargets(TargetStore *store, uint32_t finishedFrame);

uint32_t LiveTargetCount(const TargetStore *store);

}  // namespace gfxvk
#endif  // T6_VULKAN
