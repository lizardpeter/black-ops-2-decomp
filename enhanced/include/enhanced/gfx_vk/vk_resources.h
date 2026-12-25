// enhanced/include/enhanced/gfx_vk/vk_resources.h: the Vulkan renderer's images and buffers (docs/vulkan-renderer.md,
// "Textures and samplers", "Memory"), and the uploads that fill them.
//
// Formats arrive as the engine has them, DXGI values (a GfxImage's load def, R_InitRenderTargets' table), and are
// turned into Vulkan formats here, once. Uploads take a whole subresource the way ID3D11DeviceContext::UpdateSubresource
// does (one mip of one layer, with the caller's row and slice pitches) into a staging buffer, and are recorded into one
// command buffer that FlushUploads submits; a batch larger than the staging buffer is split across flushes, down to a
// row of blocks at a time. One Resources serves every thread (the engine creates textures and buffers on its loading
// threads while the render thread and the workers draw): each call takes its lock (vk_lock.h), so a batch is never
// begun again while another thread's submission of it is still running, and the calls that make up another (an upload
// that flushes a full batch) take it again on the same thread.
//
// Freestanding: no C++ library and no allocation beyond the device's (vk_memory.h).
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_resources.h"  // the Direct3D 12 renderer's
#endif
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_memory.h"
#include "enhanced/gfx_vk/vk_lock.h"

namespace gfx {

// What a view shows of a one-channel or padded format.
enum Swizzle : uint8_t
{
	SWIZZLE_IDENTITY,
	SWIZZLE_ALPHA_FROM_RED,  // DXGI A8_UNORM, kept as R8 with (0, 0, 0, R)
	SWIZZLE_ALPHA_ONE,       // DXGI B8G8R8X8: the padding byte reads as 1
};

struct FormatInfo
{
	VkFormat format;        // VK_FORMAT_UNDEFINED when Vulkan has no equivalent
	uint8_t blockSize;      // 1, or 4 for the block-compressed formats
	uint8_t bytesPerBlock;  // bytes per texel, or per 4x4 block
	bool depth;
	bool stencil;
	bool typeless;          // a DXGI *_TYPELESS family: the image takes views of the family's other formats
	Swizzle swizzle;
};

// The Vulkan form of a DXGI format, false when the renderer has none (the format is outside what D3D11 textures and
// targets use). The depth families are depth formats whichever member names them: R32G8X24_TYPELESS (19) and
// R32_FLOAT_X8X24_TYPELESS (21) are D32_SFLOAT_S8_UINT, R32_TYPELESS (39) D32_SFLOAT, R24G8_TYPELESS (44) and
// R24_UNORM_X8_TYPELESS (46) D24_UNORM_S8_UINT, as R_InitRenderTargets creates depth buffers (resource 19/39/44,
// shader view 21/41/46). R32_FLOAT (41) asked for directly is a colour format.
bool DescribeDxgiFormat(uint32_t dxgiFormat, FormatInfo *info);

enum BufferKind : uint32_t
{
	BUFFER_STATIC,    // device-local, filled by UploadBuffer (vertex and index buffers loaded with a zone)
	BUFFER_DYNAMIC,   // written by the CPU every frame: device-local and host-visible where the device has it
	                  // (Resizable BAR), host-visible otherwise; Buffer::memory.mapped is where to write
	BUFFER_STAGING,   // host-visible, a copy's source
	BUFFER_READBACK,  // host-visible (and cached where possible), a copy's destination
};

constexpr VkBufferUsageFlags BUFFER_USE_VERTICES = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, BUFFER_USE_INDICES = VK_BUFFER_USAGE_INDEX_BUFFER_BIT;

struct BufferDesc
{
	VkDeviceSize size;
	VkBufferUsageFlags usage;  // vertex, index, uniform...; the transfer bits the kind needs are added
	BufferKind kind;
};

struct Buffer
{
	VkBuffer handle;
	Allocation memory;
	VkDeviceSize size;
	BufferKind kind;
};

enum ImageType : uint32_t
{
	IMAGE_2D,
	IMAGE_3D,
	IMAGE_CUBE,
};

enum ImageUsage : uint32_t
{
	IMAGE_SAMPLED = 1,
	IMAGE_COLOR_TARGET = 2,
	IMAGE_DEPTH_TARGET = 4,
	IMAGE_STORAGE = 8,
};

enum : uint32_t { IMAGE_MAX_MIPS = 16 };  // 32768 x 32768 and down; the engine's sizes are 16 bits

struct ImageDesc
{
	ImageType type;
	uint32_t width, height, depth;  // depth is 1 except for IMAGE_3D
	uint32_t mips;
	uint32_t dxgiFormat;
	uint32_t samples;               // 1 unless multisampled (a target, never sampled with mips)
	uint32_t usage;                 // ImageUsage bits
};

struct Image
{
	VkImage handle;
	Allocation memory;
	ImageDesc desc;
	FormatInfo info;
	VkFormat format;                // info.format, or the depth format the device can use instead
	VkImageAspectFlags aspect;      // every aspect of the format
	uint32_t layers;                // 6 for a cube, else 1
	VkImageView view;               // sampled: every mip and layer (only depth of a depth-stencil format)
	VkImageView targetView;         // mip 0 and every layer as an attachment; null unless a target
	VkImageLayout layout;           // every subresource's layout between upload batches
	bool pending;                   // in the batch being recorded
	// A view of another image (vk_texture.h, CreateEngineTextureView): handle, format and sizes are the owner's, `view`
	// is this one's own, and only the view is destroyed with it. Null for an image that owns its memory.
	Image *owner;
	uint32_t refs;                  // the engine's references (vk_texture.h); 0 outside a TextureStore
	uint32_t baseMip;               // a view's first mip of its owner's (0 for an image that owns its memory)
	// A target's layout per mip, kept by the passes that draw into and read it (vk_pass.h); every layer of a mip is in
	// the same layout. Images that are not targets stay in `layout` between upload batches instead.
	VkImageLayout mipLayouts[IMAGE_MAX_MIPS];
	uint32_t dynamic;               // a CPU-writable texture's slot in its TextureStore (vk_texture.h) plus one; 0 if not
};

enum : uint32_t { STAGING_ROW_ALIGNMENT = 1 };  // a staging texture's rows are packed
constexpr VkImageViewType VIEW_2D = VK_IMAGE_VIEW_TYPE_2D, VIEW_2D_ARRAY = VK_IMAGE_VIEW_TYPE_2D_ARRAY,
                          VIEW_3D = VK_IMAGE_VIEW_TYPE_3D, VIEW_CUBE = VK_IMAGE_VIEW_TYPE_CUBE;

// A view of part of an image, as a Direct3D view description picks it: a format of the image's family, mips and the
// aspect (a depth image is seen as its depth).
struct ImageViewDesc
{
	VkImageViewType type;
	VkFormat format;
	VkImageAspectFlags aspect;
	uint32_t baseMip, mips;
	Swizzle swizzle;
};

enum : uint32_t { RESOURCES_MAX_PENDING = 1024 };

struct Resources
{
	Device *device;
	Allocator *allocator;
	Buffer staging;
	VkDeviceSize stagingUsed;
	VkCommandPool pool;
	VkCommandBuffer commands;
	VkFence fence;
	bool recording;
	Image *pending[RESOURCES_MAX_PENDING];  // images written in the batch: made readable again when it is submitted
	uint32_t pendingCount;
	RecursiveLockState lock;  // every call below holds it
};

// The staging buffer is `stagingSize` bytes (0 picks 32 MiB).
bool InitResources(Resources *resources, Device *device, Allocator *allocator, VkDeviceSize stagingSize);
// Submits what is recorded and waits for it, then destroys the staging buffer and the command pool.
void DestroyResources(Resources *resources);

bool CreateBuffer(Resources *resources, const BufferDesc *desc, Buffer *buffer);
// The GPU must be done with the buffer (the frame that used it has finished).
void DestroyBuffer(Resources *resources, Buffer *buffer);

// Creates the image and its views. The memory is device-local; the contents are undefined until uploaded or drawn.
// False, with a message, when the format can't be used the way `usage` asks on this device.
bool CreateImage(Resources *resources, const ImageDesc *desc, Image *image);
// Waits for the batch if the image is in it; the GPU must be done with the image otherwise. For a view of another
// image (`owner` set) only its view goes.
void DestroyImage(Resources *resources, Image *image);
// A view of `image` (every layer), null on failure. The format must be the image's own, or of its family when the image
// was made mutable (a *_TYPELESS format).
VkImageView CreateImageView(Resources *resources, const Image *image, const ImageViewDesc *desc);
// The same as an attachment, and the end of either.
inline VkImageView CreateAttachmentView(Resources *resources, const Image *image, const ImageViewDesc *desc)
{
	return CreateImageView(resources, image, desc);
}
inline void DestroyView(const Device *device, VkImageView view)
{
	device->vk.DestroyImageView(device->handle, view, nullptr);
}
// The most samples the device's colour and depth targets both take that is no more than `wanted` (1 if none is):
// Direct3D 11 hardware takes 2, 4 and 8 for the engine's formats, a Vulkan device may not (lavapipe takes 1 and 4).
uint32_t SupportedSamples(const Device *device, uint32_t wanted);

// Buffer contents. A static buffer is written through staging, in queue order, wherever its memory is; the other
// kinds are copied straight into their mapped memory (keeping clear of what the GPU is reading is the caller's job).
bool UploadBuffer(Resources *resources, Buffer *buffer, VkDeviceSize offset, const void *data, VkDeviceSize size);
// One subresource (mip `mip` of layer `layer`: a cube's face, 0 otherwise) from `data`, whose rows of texels (or of
// 4x4 blocks) are `rowPitch` bytes apart and whose 3D slices are `slicePitch` bytes apart.
bool UploadImage(Resources *resources, Image *image, uint32_t mip, uint32_t layer, const void *data, uint32_t rowPitch, uint32_t slicePitch);
// A copy between buffers (CopyResource, CopySubresourceRegion on buffers), recorded into the batch after the uploads
// before it.
bool CopyBuffer(Resources *resources, Buffer *from, VkDeviceSize fromOffset, Buffer *to, VkDeviceSize toOffset, VkDeviceSize size);
// Submits the batch and waits for it; the images written are left ready to be sampled.
bool FlushUploads(Resources *resources);

// The size of one subresource, tightly packed: bytes per row of blocks, rows of blocks, and slices.
void SubresourceSize(const Image *image, uint32_t mip, uint32_t *rowBytes, uint32_t *rows, uint32_t *slices);
// Copies a subresource of a colour image back into `out`, tightly packed (SubresourceSize). Synchronous; for tests and
// screenshots.
bool ReadImage(Resources *resources, Image *image, uint32_t mip, uint32_t layer, void *out);

}  // namespace gfx
#endif  // T6_VULKAN
