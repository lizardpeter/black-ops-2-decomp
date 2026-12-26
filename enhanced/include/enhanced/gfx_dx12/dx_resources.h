// enhanced/include/enhanced/gfx_dx12/dx_resources.h: the Direct3D 12 renderer's memory, buffers and images, and the
// uploads that fill them: vk_memory.h's and vk_resources.h's counterparts, with the same names and rules.
//
// Formats are DXGI's throughout. A depth image is made typeless and viewed as depth or as what a shader reads. Buffers
// and images are placed in 64 MiB heaps; buffers, targets and other textures never share one, which every tier of
// hardware allows.
//
// States. A texture rests where shaders read it; a target's mips are each in the state its last use left
// (Image::mipLayouts, moved by dx_pass.cpp); buffers in ordinary memory go from the common state to what a
// command list first does with them by themselves, and back when it has run.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_device.h"
#include "enhanced/gfx_vk/vk_memory.h"
#include "enhanced/gfx_vk/vk_lock.h"

namespace gfx {

enum Swizzle : uint8_t { SWIZZLE_IDENTITY };  // DXGI's formats need none

struct FormatInfo
{
	DXGI_FORMAT format;  // as a view: typed; the depth format for a depth family
	uint8_t blockSize;
	uint8_t bytesPerBlock;
	bool depth;
	bool stencil;
	bool typeless;
	Swizzle swizzle;
};
bool DescribeDxgiFormat(uint32_t dxgiFormat, FormatInfo *info);

enum BufferKind : uint32_t { BUFFER_STATIC, BUFFER_DYNAMIC, BUFFER_STAGING, BUFFER_READBACK };
constexpr uint32_t BUFFER_USE_VERTICES = 1, BUFFER_USE_INDICES = 2;

struct BufferDesc
{
	DeviceSize size;
	uint32_t usage;
	BufferKind kind;
};

struct Buffer
{
	ID3D12Resource *handle;
	Allocation memory;
	DeviceSize size;
	BufferKind kind;
	D3D12_GPU_VIRTUAL_ADDRESS address;
};

enum ImageType : uint32_t { IMAGE_2D, IMAGE_3D, IMAGE_CUBE };
enum ImageUsage : uint32_t { IMAGE_SAMPLED = 1, IMAGE_COLOR_TARGET = 2, IMAGE_DEPTH_TARGET = 4, IMAGE_STORAGE = 8 };
enum : uint32_t { IMAGE_MAX_MIPS = 16 };

struct ImageDesc
{
	ImageType type;
	uint32_t width, height, depth;
	uint32_t mips;
	uint32_t dxgiFormat;
	uint32_t samples;
	uint32_t usage;
};

struct Image
{
	ID3D12Resource *handle;
	Allocation memory;
	ImageDesc desc;
	FormatInfo info;
	DXGI_FORMAT format;
	AspectFlags aspect;
	uint32_t layers;
	ViewHandle view;
	ViewHandle targetView;   // none: targets are drawn into through TargetViews
	bool pending;            // in the batch being recorded
	bool uploading;          // and in the copy state there
	Image *owner;
	uint32_t refs;
	uint32_t baseMip;
	D3D12_RESOURCE_STATES mipLayouts[IMAGE_MAX_MIPS];  // every layer and plane of a mip is in one state
	uint32_t dynamic;
};

constexpr D3D12_RESOURCE_STATES STATE_READ = static_cast<D3D12_RESOURCE_STATES>(
	D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
constexpr D3D12_RESOURCE_STATES STATE_DEPTH_READ = static_cast<D3D12_RESOURCE_STATES>(STATE_READ | D3D12_RESOURCE_STATE_DEPTH_READ);

enum ViewType : uint32_t { VIEW_2D, VIEW_2D_ARRAY, VIEW_3D, VIEW_CUBE };
struct ImageViewDesc
{
	ViewType type;
	DXGI_FORMAT format;
	AspectFlags aspect;
	uint32_t baseMip, mips;
	Swizzle swizzle;
};

enum : uint32_t { RESOURCES_MAX_PENDING = 1024 };

struct Resources
{
	Device *device;
	Allocator *allocator;
	Buffer staging;
	DeviceSize stagingUsed;
	ID3D12CommandAllocator *pool;
	ID3D12GraphicsCommandList *commands;
	ID3D12Fence *fence;
	uint64_t batches;  // submitted
	bool recording;
	Image *pending[RESOURCES_MAX_PENDING];
	uint32_t pendingCount;
	RecursiveLockState lock;
};

bool InitResources(Resources *resources, Device *device, Allocator *allocator, DeviceSize stagingSize);
void DestroyResources(Resources *resources);
bool CreateBuffer(Resources *resources, const BufferDesc *desc, Buffer *buffer);
void DestroyBuffer(Resources *resources, Buffer *buffer);
bool CreateImage(Resources *resources, const ImageDesc *desc, Image *image);
void DestroyImage(Resources *resources, Image *image);
ViewHandle CreateImageView(Resources *resources, const Image *image, const ImageViewDesc *desc);
ViewHandle CreateAttachmentView(Resources *resources, const Image *image, const ImageViewDesc *desc);
inline void DestroyView(const Device *device, ViewHandle view) { ReturnDescriptor(device, view); }
uint32_t SupportedSamples(const Device *device, uint32_t wanted);
bool UploadBuffer(Resources *resources, Buffer *buffer, DeviceSize offset, const void *data, DeviceSize size);
bool UploadImage(Resources *resources, Image *image, uint32_t mip, uint32_t layer, const void *data, uint32_t rowPitch, uint32_t slicePitch);
bool CopyBuffer(Resources *resources, Buffer *from, DeviceSize fromOffset, Buffer *to, DeviceSize toOffset, DeviceSize size);
bool FlushUploads(Resources *resources);
void SubresourceSize(const Image *image, uint32_t mip, uint32_t *rowBytes, uint32_t *rows, uint32_t *slices);
bool ReadImage(Resources *resources, Image *image, uint32_t mip, uint32_t layer, void *out);

// The member of a format's family with no type, which a resource viewed as several of them is made with.
DXGI_FORMAT TypelessFormat(DXGI_FORMAT format);
// The state an image's mips are in when nothing is being done with them.
inline D3D12_RESOURCE_STATES RestingState(const Image *image) { return image->info.depth ? STATE_DEPTH_READ : STATE_READ; }
// Where a copy finds a subresource laid out in a buffer: rows are at multiples of 256 bytes.
enum : uint32_t { COPY_ROW_ALIGNMENT = 256, COPY_OFFSET_ALIGNMENT = 512, STAGING_ROW_ALIGNMENT = COPY_ROW_ALIGNMENT };

}  // namespace gfx
#endif  // T6_D3D12
