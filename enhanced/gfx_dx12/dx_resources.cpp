// enhanced/gfx_dx12/dx_resources.cpp: memory, buffers, images and uploads (dx_resources.h).
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_resources.h"

#include <string.h>

namespace gfx {
namespace {

// Memory types (vk_memory.h's `type`): what a heap may hold, and whose memory it is.
enum MemoryType : uint32_t { MEMORY_BUFFERS, MEMORY_TEXTURES, MEMORY_TARGETS, MEMORY_UPLOAD, MEMORY_READBACK };

DeviceSize AlignUp(DeviceSize value, DeviceSize alignment)
{
	return (value + alignment - 1) / alignment * alignment;
}

uint32_t Max1(uint32_t value)
{
	return value == 0 ? 1 : value;
}

void Message(const Resources *resources, const char *text)
{
	if (resources->device->host.message != nullptr)
		resources->device->host.message(text);
}

enum : uint8_t { FORMAT_DEPTH = 1, FORMAT_STENCIL = 2, FORMAT_TYPELESS = 4 };

struct FormatEntry
{
	uint8_t dxgi;
	uint8_t view;   // the typed format it is viewed as
	uint8_t blockSize;
	uint8_t bytesPerBlock;
	uint8_t flags;
};

// The formats the engine's textures, targets and vertices use (DXGI_FORMAT values).
const FormatEntry FORMATS[] = {
	{1, 2, 1, 16, FORMAT_TYPELESS}, {2, 2, 1, 16, 0}, {3, 3, 1, 16, 0}, {4, 4, 1, 16, 0},
	{6, 6, 1, 12, 0}, {7, 7, 1, 12, 0}, {8, 8, 1, 12, 0},
	{9, 10, 1, 8, FORMAT_TYPELESS}, {10, 10, 1, 8, 0}, {11, 11, 1, 8, 0}, {12, 12, 1, 8, 0}, {13, 13, 1, 8, 0}, {14, 14, 1, 8, 0},
	{15, 16, 1, 8, FORMAT_TYPELESS}, {16, 16, 1, 8, 0}, {17, 17, 1, 8, 0}, {18, 18, 1, 8, 0},
	{19, 20, 1, 8, FORMAT_DEPTH | FORMAT_STENCIL | FORMAT_TYPELESS}, {20, 20, 1, 8, FORMAT_DEPTH | FORMAT_STENCIL},
	{21, 20, 1, 8, FORMAT_DEPTH | FORMAT_STENCIL | FORMAT_TYPELESS},
	{23, 24, 1, 4, FORMAT_TYPELESS}, {24, 24, 1, 4, 0}, {25, 25, 1, 4, 0}, {26, 26, 1, 4, 0},
	{27, 28, 1, 4, FORMAT_TYPELESS}, {28, 28, 1, 4, 0}, {29, 29, 1, 4, 0}, {30, 30, 1, 4, 0}, {31, 31, 1, 4, 0}, {32, 32, 1, 4, 0},
	{33, 35, 1, 4, FORMAT_TYPELESS}, {34, 34, 1, 4, 0}, {35, 35, 1, 4, 0}, {36, 36, 1, 4, 0}, {37, 37, 1, 4, 0}, {38, 38, 1, 4, 0},
	{39, 40, 1, 4, FORMAT_DEPTH | FORMAT_TYPELESS}, {40, 40, 1, 4, FORMAT_DEPTH},
	{41, 41, 1, 4, 0}, {42, 42, 1, 4, 0}, {43, 43, 1, 4, 0},
	{44, 45, 1, 4, FORMAT_DEPTH | FORMAT_STENCIL | FORMAT_TYPELESS}, {45, 45, 1, 4, FORMAT_DEPTH | FORMAT_STENCIL},
	{46, 45, 1, 4, FORMAT_DEPTH | FORMAT_STENCIL | FORMAT_TYPELESS},
	{48, 49, 1, 2, FORMAT_TYPELESS}, {49, 49, 1, 2, 0}, {50, 50, 1, 2, 0}, {51, 51, 1, 2, 0}, {52, 52, 1, 2, 0},
	{53, 56, 1, 2, FORMAT_TYPELESS}, {54, 54, 1, 2, 0}, {55, 55, 1, 2, FORMAT_DEPTH}, {56, 56, 1, 2, 0}, {57, 57, 1, 2, 0},
	{58, 58, 1, 2, 0}, {59, 59, 1, 2, 0},
	{60, 61, 1, 1, FORMAT_TYPELESS}, {61, 61, 1, 1, 0}, {62, 62, 1, 1, 0}, {63, 63, 1, 1, 0}, {64, 64, 1, 1, 0}, {65, 65, 1, 1, 0},
	{70, 71, 4, 8, FORMAT_TYPELESS}, {71, 71, 4, 8, 0}, {72, 72, 4, 8, 0},
	{73, 74, 4, 16, FORMAT_TYPELESS}, {74, 74, 4, 16, 0}, {75, 75, 4, 16, 0},
	{76, 77, 4, 16, FORMAT_TYPELESS}, {77, 77, 4, 16, 0}, {78, 78, 4, 16, 0},
	{79, 80, 4, 8, FORMAT_TYPELESS}, {80, 80, 4, 8, 0}, {81, 81, 4, 8, 0},
	{82, 83, 4, 16, FORMAT_TYPELESS}, {83, 83, 4, 16, 0}, {84, 84, 4, 16, 0},
	{85, 85, 1, 2, 0}, {86, 86, 1, 2, 0}, {87, 87, 1, 4, 0}, {88, 88, 1, 4, 0},
	{90, 87, 1, 4, FORMAT_TYPELESS}, {91, 91, 1, 4, 0}, {92, 88, 1, 4, FORMAT_TYPELESS}, {93, 93, 1, 4, 0},
	{94, 95, 4, 16, FORMAT_TYPELESS}, {95, 95, 4, 16, 0}, {96, 96, 4, 16, 0},
	{97, 98, 4, 16, FORMAT_TYPELESS}, {98, 98, 4, 16, 0}, {99, 99, 4, 16, 0},
	{115, 115, 1, 2, 0},
};

// What a shader reads of a depth format.
DXGI_FORMAT DepthReadFormat(DXGI_FORMAT format)
{
	switch (format)
	{
	case DXGI_FORMAT_D32_FLOAT_S8X24_UINT: return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
	case DXGI_FORMAT_D32_FLOAT: return DXGI_FORMAT_R32_FLOAT;
	case DXGI_FORMAT_D24_UNORM_S8_UINT: return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
	case DXGI_FORMAT_D16_UNORM: return DXGI_FORMAT_R16_UNORM;
	default: return format;
	}
}

uint32_t Planes(const Image *image)
{
	return image->info.stencil ? 2 : 1;
}

// Every subresource of one mip.
void Transition(ID3D12GraphicsCommandList *commands, const Image *image, uint32_t mip, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
{
	D3D12_RESOURCE_BARRIER barriers[12];
	uint32_t count = 0;
	for (uint32_t i = 0; i < image->layers * Planes(image); ++i)
	{
		D3D12_RESOURCE_BARRIER &barrier = barriers[count++];
		barrier = {};
		barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		barrier.Transition.pResource = image->handle;
		barrier.Transition.Subresource = mip + i * image->desc.mips;
		barrier.Transition.StateBefore = from;
		barrier.Transition.StateAfter = to;
	}
	commands->ResourceBarrier(count, barriers);
}

bool BeginBatch(Resources *resources)
{
	if (resources->recording)
		return true;
	if (FAILED(resources->pool->Reset()) || FAILED(resources->commands->Reset(resources->pool, nullptr)))
		return false;
	resources->recording = true;
	resources->stagingUsed = 0;
	return true;
}

bool AddPending(Resources *resources, Image *image)
{
	if (!image->pending)
	{
		if (resources->pendingCount == RESOURCES_MAX_PENDING && !FlushUploads(resources))
			return false;
		if (!BeginBatch(resources))
			return false;
		image->pending = true;
		resources->pending[resources->pendingCount++] = image;
	}
	return true;
}

// The image in the batch, ready to be copied into.
bool AddUpload(Resources *resources, Image *image)
{
	if (!AddPending(resources, image))
		return false;
	if (!image->uploading)
	{
		for (uint32_t mip = 0; mip < image->desc.mips; ++mip)
			if (image->mipLayouts[mip] != D3D12_RESOURCE_STATE_COPY_DEST)
			{
				Transition(resources->commands, image, mip, image->mipLayouts[mip], D3D12_RESOURCE_STATE_COPY_DEST);
				image->mipLayouts[mip] = D3D12_RESOURCE_STATE_COPY_DEST;
			}
		image->uploading = true;
	}
	return true;
}

D3D12_RESOURCE_DESC BufferResource(DeviceSize size)
{
	D3D12_RESOURCE_DESC info = {};
	info.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	info.Width = size;
	info.Height = 1;
	info.DepthOrArraySize = 1;
	info.MipLevels = 1;
	info.SampleDesc.Count = 1;
	info.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	return info;
}

}  // namespace

bool MakeMemoryBlock(Device *device, uint32_t type, DeviceSize size, MemoryHandle *memory, void **mapped)
{
	*mapped = nullptr;  // each buffer is mapped by itself
	D3D12_HEAP_DESC desc = {};
	desc.SizeInBytes = AlignUp(size, D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT);
	desc.Properties.Type = type == MEMORY_UPLOAD ? D3D12_HEAP_TYPE_UPLOAD : type == MEMORY_READBACK ? D3D12_HEAP_TYPE_READBACK : D3D12_HEAP_TYPE_DEFAULT;
	desc.Alignment = type == MEMORY_TARGETS ? D3D12_DEFAULT_MSAA_RESOURCE_PLACEMENT_ALIGNMENT : D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
	if (type == MEMORY_TARGETS)
		desc.SizeInBytes = AlignUp(size, D3D12_DEFAULT_MSAA_RESOURCE_PLACEMENT_ALIGNMENT);
	desc.Flags = type == MEMORY_TEXTURES ? D3D12_HEAP_FLAG_ALLOW_ONLY_NON_RT_DS_TEXTURES
		: type == MEMORY_TARGETS ? D3D12_HEAP_FLAG_ALLOW_ONLY_RT_DS_TEXTURES : D3D12_HEAP_FLAG_ALLOW_ONLY_BUFFERS;
	return SUCCEEDED(device->handle->CreateHeap(&desc, __uuidof(ID3D12Heap), reinterpret_cast<void **>(memory)));
}

void FreeMemoryBlock(Device *, MemoryHandle memory)
{
	memory->Release();
}

DeviceSize SharedBlockSize(const Device *)
{
	return 64ull << 20;
}

DXGI_FORMAT TypelessFormat(DXGI_FORMAT format)
{
	const uint32_t f = format;
	struct Family { uint8_t first, last; };
	static const Family FAMILIES[] = {{1, 4}, {5, 8}, {9, 14}, {15, 18}, {19, 22}, {23, 25}, {27, 32}, {33, 38}, {39, 43}, {44, 47},
		{48, 52}, {53, 59}, {60, 64}, {70, 72}, {73, 75}, {76, 78}, {79, 81}, {82, 84}, {94, 96}, {97, 99}};
	for (const Family &family : FAMILIES)
		if (f >= family.first && f <= family.last)
			return static_cast<DXGI_FORMAT>(family.first);
	if (f == 87 || f == 91)
		return DXGI_FORMAT_B8G8R8A8_TYPELESS;
	if (f == 88 || f == 93)
		return DXGI_FORMAT_B8G8R8X8_TYPELESS;
	return format;
}

bool DescribeDxgiFormat(uint32_t dxgiFormat, FormatInfo *info)
{
	for (const FormatEntry &entry : FORMATS)
	{
		if (entry.dxgi != dxgiFormat)
			continue;
		info->format = static_cast<DXGI_FORMAT>(entry.view);
		info->blockSize = entry.blockSize;
		info->bytesPerBlock = entry.bytesPerBlock;
		info->depth = (entry.flags & FORMAT_DEPTH) != 0;
		info->stencil = (entry.flags & FORMAT_STENCIL) != 0;
		info->typeless = (entry.flags & FORMAT_TYPELESS) != 0;
		info->swizzle = SWIZZLE_IDENTITY;
		return true;
	}
	memset(info, 0, sizeof(*info));
	return false;
}

bool InitResources(Resources *resources, Device *device, Allocator *allocator, DeviceSize stagingSize)
{
	memset(resources, 0, sizeof(*resources));
	resources->device = device;
	resources->allocator = allocator;
	BufferDesc staging = {};
	staging.size = stagingSize != 0 ? stagingSize : 32ull << 20;
	staging.kind = BUFFER_STAGING;
	ID3D12Device *const d3d = device->handle;
	if (FAILED(d3d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), reinterpret_cast<void **>(&resources->pool))) ||
	    FAILED(d3d->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, resources->pool, nullptr, __uuidof(ID3D12GraphicsCommandList),
	        reinterpret_cast<void **>(&resources->commands))) ||
	    FAILED(resources->commands->Close()) ||
	    FAILED(d3d->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), reinterpret_cast<void **>(&resources->fence))) ||
	    !CreateBuffer(resources, &staging, &resources->staging))
	{
		DestroyResources(resources);
		return false;
	}
	return true;
}

void DestroyResources(Resources *resources)
{
	if (resources->device == nullptr)
		return;
	{
		RecursiveLock lock(&resources->lock);
		FlushUploads(resources);
		DestroyBuffer(resources, &resources->staging);
		Release(resources->fence);
		Release(resources->commands);
		Release(resources->pool);
	}
	memset(resources, 0, sizeof(*resources));
}

bool CreateBuffer(Resources *resources, const BufferDesc *desc, Buffer *buffer)
{
	memset(buffer, 0, sizeof(*buffer));
	buffer->memory.range = MEMORY_NO_RANGE;
	if (desc->size == 0)
		return false;
	const D3D12_RESOURCE_DESC info = BufferResource(desc->size);
	const DeviceSize size = AlignUp(desc->size, D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT);
	const uint32_t type = desc->kind == BUFFER_STATIC ? MEMORY_BUFFERS : desc->kind == BUFFER_READBACK ? MEMORY_READBACK : MEMORY_UPLOAD;
	const D3D12_RESOURCE_STATES state = desc->kind == BUFFER_STATIC ? D3D12_RESOURCE_STATE_COMMON
		: desc->kind == BUFFER_READBACK ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_GENERIC_READ;
	void *mapped = nullptr;
	const D3D12_RANGE none = {0, 0};
	if (!Allocate(resources->allocator, type, size, D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT, &buffer->memory) ||
	    FAILED(resources->device->handle->CreatePlacedResource(buffer->memory.memory, buffer->memory.offset, &info, state, nullptr,
	        __uuidof(ID3D12Resource), reinterpret_cast<void **>(&buffer->handle))) ||
	    (desc->kind != BUFFER_STATIC && FAILED(buffer->handle->Map(0, desc->kind == BUFFER_READBACK ? nullptr : &none, &mapped))))
	{
		Release(buffer->handle);
		Free(resources->allocator, &buffer->memory);
		memset(buffer, 0, sizeof(*buffer));
		Message(resources, "Direct3D 12: out of memory for a buffer");
		return false;
	}
	buffer->memory.mapped = mapped;
	buffer->address = buffer->handle->GetGPUVirtualAddress();
	buffer->size = desc->size;
	buffer->kind = desc->kind;
	return true;
}

void DestroyBuffer(Resources *resources, Buffer *buffer)
{
	RecursiveLock lock(&resources->lock);
	if (buffer->handle == nullptr)
		return;
	if (resources->recording && buffer->kind == BUFFER_STATIC)
		FlushUploads(resources);  // a copy into it may be recorded
	Release(buffer->handle);
	Free(resources->allocator, &buffer->memory);
	memset(buffer, 0, sizeof(*buffer));
}

ViewHandle CreateImageView(Resources *resources, const Image *image, const ImageViewDesc *desc)
{
	D3D12_SHADER_RESOURCE_VIEW_DESC info = {};
	info.Format = desc->aspect & ASPECT_DEPTH ? DepthReadFormat(desc->format) : desc->format;
	info.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	if (desc->type == VIEW_CUBE)
	{
		info.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
		info.TextureCube.MostDetailedMip = desc->baseMip;
		info.TextureCube.MipLevels = desc->mips;
	}
	else if (desc->type == VIEW_3D)
	{
		info.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
		info.Texture3D.MostDetailedMip = desc->baseMip;
		info.Texture3D.MipLevels = desc->mips;
	}
	else if (image->desc.samples > 1)
		info.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DMS;
	else
	{
		info.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		info.Texture2D.MostDetailedMip = desc->baseMip;
		info.Texture2D.MipLevels = desc->mips;
	}
	const ViewHandle view = TakeDescriptor(resources->device, DESCRIPTOR_TEXTURE);
	if (view != 0)
		resources->device->handle->CreateShaderResourceView(image->handle, &info, CpuDescriptor(resources->device, view));
	else
		Message(resources, "Direct3D 12: no room for another texture view");
	return view;
}

ViewHandle CreateAttachmentView(Resources *resources, const Image *image, const ImageViewDesc *desc)
{
	Device *const device = resources->device;
	const bool many = image->desc.samples > 1, layers = image->layers > 1;
	const ViewHandle view = TakeDescriptor(device, image->info.depth ? DESCRIPTOR_DEPTH : DESCRIPTOR_COLOR);
	if (view == 0)
		return 0;
	if (image->info.depth)
	{
		D3D12_DEPTH_STENCIL_VIEW_DESC info = {};
		info.Format = desc->format;
		info.ViewDimension = many ? D3D12_DSV_DIMENSION_TEXTURE2DMS : layers ? D3D12_DSV_DIMENSION_TEXTURE2DARRAY : D3D12_DSV_DIMENSION_TEXTURE2D;
		if (layers && !many)
		{
			info.Texture2DArray.MipSlice = desc->baseMip;
			info.Texture2DArray.ArraySize = image->layers;
		}
		else if (!many)
			info.Texture2D.MipSlice = desc->baseMip;
		device->handle->CreateDepthStencilView(image->handle, &info, CpuDescriptor(device, view));
		return view;
	}
	D3D12_RENDER_TARGET_VIEW_DESC info = {};
	info.Format = desc->format;
	info.ViewDimension = many ? D3D12_RTV_DIMENSION_TEXTURE2DMS : layers ? D3D12_RTV_DIMENSION_TEXTURE2DARRAY : D3D12_RTV_DIMENSION_TEXTURE2D;
	if (layers && !many)
	{
		info.Texture2DArray.MipSlice = desc->baseMip;
		info.Texture2DArray.ArraySize = image->layers;
	}
	else if (!many)
		info.Texture2D.MipSlice = desc->baseMip;
	device->handle->CreateRenderTargetView(image->handle, &info, CpuDescriptor(device, view));
	return view;
}

uint32_t SupportedSamples(const Device *device, uint32_t wanted)
{
	const DXGI_FORMAT FORMATS_USED[] = {DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_D24_UNORM_S8_UINT};
	for (uint32_t samples = 8; samples > 1; samples /= 2)
	{
		if (samples > wanted)
			continue;
		bool all = true;
		for (const DXGI_FORMAT format : FORMATS_USED)
		{
			D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS levels = {format, samples, D3D12_MULTISAMPLE_QUALITY_LEVELS_FLAG_NONE, 0};
			all = all && SUCCEEDED(device->handle->CheckFeatureSupport(D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS, &levels, sizeof(levels))) && levels.NumQualityLevels != 0;
		}
		if (all)
			return samples;
	}
	return 1;
}

bool CreateImage(Resources *resources, const ImageDesc *desc, Image *image)
{
	RecursiveLock lock(&resources->lock);
	memset(image, 0, sizeof(*image));
	image->memory.range = MEMORY_NO_RANGE;
	if (!DescribeDxgiFormat(desc->dxgiFormat, &image->info))
	{
		Message(resources, "Direct3D 12: an image format the renderer has no description of");
		return false;
	}
	const bool target = (desc->usage & (IMAGE_COLOR_TARGET | IMAGE_DEPTH_TARGET)) != 0;
	image->desc = *desc;
	image->desc.width = Max1(desc->width);
	image->desc.height = Max1(desc->height);
	image->desc.depth = desc->type == IMAGE_3D ? Max1(desc->depth) : 1;
	image->desc.mips = Max1(desc->mips);
	image->desc.samples = Max1(desc->samples);
	image->format = image->info.format;
	image->aspect = image->info.depth ? ASPECT_DEPTH | (image->info.stencil ? ASPECT_STENCIL : 0) : ASPECT_COLOR;
	image->layers = desc->type == IMAGE_CUBE ? 6 : 1;
	D3D12_RESOURCE_DESC info = {};
	info.Dimension = desc->type == IMAGE_3D ? D3D12_RESOURCE_DIMENSION_TEXTURE3D : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	info.Width = image->desc.width;
	info.Height = image->desc.height;
	// block-compressed: the first mip in whole blocks (the engine has a few that aren't)
	if (image->info.blockSize > 1)
	{
		info.Width = AlignUp(info.Width, image->info.blockSize);
		info.Height = static_cast<UINT>(AlignUp(info.Height, image->info.blockSize));
	}
	info.DepthOrArraySize = static_cast<UINT16>(desc->type == IMAGE_3D ? image->desc.depth : image->layers);
	info.MipLevels = static_cast<UINT16>(image->desc.mips);
	info.Format = image->info.typeless || image->info.depth ? TypelessFormat(image->format) : image->format;
	info.SampleDesc.Count = image->desc.samples;
	info.Flags = (desc->usage & IMAGE_COLOR_TARGET ? D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET : D3D12_RESOURCE_FLAG_NONE) |
		(desc->usage & IMAGE_DEPTH_TARGET ? D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL : D3D12_RESOURCE_FLAG_NONE) |
		(desc->usage & IMAGE_STORAGE ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE);
	ID3D12Device *const device = resources->device->handle;
	D3D12_RESOURCE_ALLOCATION_INFO needed = {UINT64_MAX, 0};
	if (!target)
	{
		// small textures may sit at multiples of 4 KiB
		info.Alignment = D3D12_SMALL_RESOURCE_PLACEMENT_ALIGNMENT;
		needed = device->GetResourceAllocationInfo(0, 1, &info);
		if (needed.Alignment != D3D12_SMALL_RESOURCE_PLACEMENT_ALIGNMENT)
			needed.SizeInBytes = UINT64_MAX;
	}
	if (needed.SizeInBytes == UINT64_MAX)
	{
		info.Alignment = 0;
		needed = device->GetResourceAllocationInfo(0, 1, &info);
	}
	const D3D12_RESOURCE_STATES first = desc->usage & IMAGE_DEPTH_TARGET ? D3D12_RESOURCE_STATE_DEPTH_WRITE
		: target ? D3D12_RESOURCE_STATE_RENDER_TARGET : D3D12_RESOURCE_STATE_COPY_DEST;
	if (needed.SizeInBytes == UINT64_MAX ||
	    !Allocate(resources->allocator, target ? MEMORY_TARGETS : MEMORY_TEXTURES, needed.SizeInBytes, needed.Alignment, &image->memory) ||
	    FAILED(device->CreatePlacedResource(image->memory.memory, image->memory.offset, &info, first, nullptr, __uuidof(ID3D12Resource),
	        reinterpret_cast<void **>(&image->handle))))
	{
		Free(resources->allocator, &image->memory);
		memset(image, 0, sizeof(*image));
		Message(resources, "Direct3D 12: an image could not be made");
		return false;
	}
	for (uint32_t mip = 0; mip < IMAGE_MAX_MIPS; ++mip)
		image->mipLayouts[mip] = first;
	if (desc->usage & (IMAGE_SAMPLED | IMAGE_STORAGE))
	{
		const ImageViewDesc view = {desc->type == IMAGE_CUBE ? VIEW_CUBE : desc->type == IMAGE_3D ? VIEW_3D : VIEW_2D, image->format,
			image->info.depth ? ASPECT_DEPTH : ASPECT_COLOR, 0, image->desc.mips, SWIZZLE_IDENTITY};
		image->view = CreateImageView(resources, image, &view);
		if (image->view == 0)
		{
			DestroyImage(resources, image);
			return false;
		}
	}
	// memory a target takes over has another resource's compression in it: it is discarded before anything else is
	// done with the target, ahead of the frame that uses it. A texture's first copy, or its rest state, does as much.
	if (!AddPending(resources, image))
	{
		DestroyImage(resources, image);
		return false;
	}
	if (target)
		resources->commands->DiscardResource(image->handle, nullptr);
	else
		image->uploading = true;
	return true;
}

void DestroyImage(Resources *resources, Image *image)
{
	RecursiveLock lock(&resources->lock);
	if (image->handle == nullptr)
		return;
	ReturnDescriptor(resources->device, image->view);
	if (image->owner == nullptr)
	{
		if (image->pending)
			FlushUploads(resources);
		Release(image->handle);
		Free(resources->allocator, &image->memory);
	}
	memset(image, 0, sizeof(*image));
}

bool UploadBuffer(Resources *resources, Buffer *buffer, DeviceSize offset, const void *data, DeviceSize size)
{
	if (offset > buffer->size || size > buffer->size - offset)
		return false;
	if (buffer->kind != BUFFER_STATIC)
	{
		if (buffer->memory.mapped == nullptr)
			return false;
		memcpy(static_cast<unsigned char *>(buffer->memory.mapped) + offset, data, size);
		return true;
	}
	RecursiveLock lock(&resources->lock);
	const unsigned char *source = static_cast<const unsigned char *>(data);
	while (size != 0)
	{
		if (!BeginBatch(resources))
			return false;
		const DeviceSize at = AlignUp(resources->stagingUsed, 16);
		const DeviceSize free = at < resources->staging.size ? resources->staging.size - at : 0;
		const DeviceSize piece = size < free ? size : free;
		if (piece == 0)
		{
			if (!FlushUploads(resources))
				return false;
			continue;
		}
		resources->stagingUsed = at + piece;
		memcpy(static_cast<unsigned char *>(resources->staging.memory.mapped) + at, source, piece);
		resources->commands->CopyBufferRegion(buffer->handle, offset, resources->staging.handle, at, piece);
		source += piece;
		offset += piece;
		size -= piece;
	}
	return true;
}

bool CopyBuffer(Resources *resources, Buffer *from, DeviceSize fromOffset, Buffer *to, DeviceSize toOffset, DeviceSize size)
{
	RecursiveLock lock(&resources->lock);
	if (fromOffset > from->size || size > from->size - fromOffset || toOffset > to->size || size > to->size - toOffset)
		return false;
	// a list of its own: its buffers start it in the common state, whatever the uploads before it did to them
	if (!FlushUploads(resources) || !BeginBatch(resources))
		return false;
	resources->commands->CopyBufferRegion(to->handle, toOffset, from->handle, fromOffset, size);
	return FlushUploads(resources);
}

void SubresourceSize(const Image *image, uint32_t mip, uint32_t *rowBytes, uint32_t *rows, uint32_t *slices)
{
	const uint32_t block = image->info.blockSize;
	*rowBytes = (Max1(image->desc.width >> mip) + block - 1) / block * image->info.bytesPerBlock;
	*rows = (Max1(image->desc.height >> mip) + block - 1) / block;
	*slices = image->desc.type == IMAGE_3D ? Max1(image->desc.depth >> mip) : 1;
}

bool UploadImage(Resources *resources, Image *image, uint32_t mip, uint32_t layer, const void *data, uint32_t rowPitch, uint32_t slicePitch)
{
	RecursiveLock lock(&resources->lock);
	if (mip >= image->desc.mips || layer >= image->layers || image->info.depth || image->desc.samples != 1)
		return false;
	uint32_t rowBytes, rows, slices;
	SubresourceSize(image, mip, &rowBytes, &rows, &slices);
	if (rowPitch < rowBytes || (slices > 1 && slicePitch < rowPitch * rows))
		return false;
	const uint32_t block = image->info.blockSize;
	const uint32_t pitch = static_cast<uint32_t>(AlignUp(rowBytes, COPY_ROW_ALIGNMENT));
	const unsigned char *source = static_cast<const unsigned char *>(data);
	for (uint32_t slice = 0; slice < slices; ++slice)
	{
		uint32_t row = 0;
		while (row < rows)
		{
			if (!AddUpload(resources, image))
				return false;
			const DeviceSize at = AlignUp(resources->stagingUsed, COPY_OFFSET_ALIGNMENT);
			const DeviceSize free = at < resources->staging.size ? resources->staging.size - at : 0;
			uint32_t count = rows - row;
			if (static_cast<DeviceSize>(count) * pitch > free)
			{
				count = static_cast<uint32_t>(free / pitch);
				if (count == 0)
				{
					if (static_cast<DeviceSize>(pitch) > resources->staging.size || !FlushUploads(resources))
						return false;
					continue;
				}
			}
			resources->stagingUsed = at + static_cast<DeviceSize>(count) * pitch;
			unsigned char *target = static_cast<unsigned char *>(resources->staging.memory.mapped) + at;
			for (uint32_t i = 0; i < count; ++i)
				memcpy(target + static_cast<DeviceSize>(i) * pitch, source + static_cast<DeviceSize>(slice) * slicePitch
					+ static_cast<DeviceSize>(row + i) * rowPitch, rowBytes);
			D3D12_TEXTURE_COPY_LOCATION to = {}, from = {};
			to.pResource = image->handle;
			to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
			to.SubresourceIndex = mip + layer * image->desc.mips;
			from.pResource = resources->staging.handle;
			from.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
			from.PlacedFootprint.Offset = at;
			from.PlacedFootprint.Footprint.Format = image->format;
			from.PlacedFootprint.Footprint.Width = rowBytes / image->info.bytesPerBlock * block;
			from.PlacedFootprint.Footprint.Height = count * block;
			from.PlacedFootprint.Footprint.Depth = 1;
			from.PlacedFootprint.Footprint.RowPitch = pitch;
			resources->commands->CopyTextureRegion(&to, 0, row * block, slice, &from, nullptr);
			row += count;
		}
	}
	return true;
}

bool FlushUploads(Resources *resources)
{
	RecursiveLock lock(&resources->lock);
	if (!resources->recording)
		return true;
	for (uint32_t i = 0; i < resources->pendingCount; ++i)
	{
		Image *image = resources->pending[i];
		if (image->uploading)
			for (uint32_t mip = 0; mip < image->desc.mips; ++mip)
			{
				Transition(resources->commands, image, mip, D3D12_RESOURCE_STATE_COPY_DEST, RestingState(image));
				image->mipLayouts[mip] = RestingState(image);
			}
		image->pending = image->uploading = false;
	}
	resources->pendingCount = 0;
	resources->recording = false;
	resources->stagingUsed = 0;
	if (FAILED(resources->commands->Close()))
	{
		Message(resources, "Direct3D 12: an upload could not be recorded");
		return false;
	}
	const uint64_t value = ++resources->batches;
	SubmitToQueue(resources->device, 1, &resources->commands, resources->fence, value);
	return WaitForFence(resources->fence, value);
}

bool ReadImage(Resources *resources, Image *image, uint32_t mip, uint32_t layer, void *out)
{
	RecursiveLock lock(&resources->lock);
	if (mip >= image->desc.mips || layer >= image->layers || image->info.depth || image->desc.samples != 1 || !FlushUploads(resources))
		return false;
	uint32_t rowBytes, rows, slices;
	SubresourceSize(image, mip, &rowBytes, &rows, &slices);
	const uint32_t pitch = static_cast<uint32_t>(AlignUp(rowBytes, COPY_ROW_ALIGNMENT));
	BufferDesc desc = {};
	desc.size = static_cast<DeviceSize>(pitch) * rows * slices;
	desc.kind = BUFFER_READBACK;
	Buffer readback;
	if (!CreateBuffer(resources, &desc, &readback))
		return false;
	bool ok = BeginBatch(resources);
	if (ok)
	{
		const D3D12_RESOURCE_STATES state = image->mipLayouts[mip];
		Transition(resources->commands, image, mip, state, D3D12_RESOURCE_STATE_COPY_SOURCE);
		D3D12_TEXTURE_COPY_LOCATION to = {}, from = {};
		from.pResource = image->handle;
		from.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
		from.SubresourceIndex = mip + layer * image->desc.mips;
		to.pResource = readback.handle;
		to.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
		to.PlacedFootprint.Footprint.Format = image->format;
		to.PlacedFootprint.Footprint.Width = rowBytes / image->info.bytesPerBlock * image->info.blockSize;
		to.PlacedFootprint.Footprint.Height = rows * image->info.blockSize;
		to.PlacedFootprint.Footprint.Depth = slices;
		to.PlacedFootprint.Footprint.RowPitch = pitch;
		resources->commands->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
		Transition(resources->commands, image, mip, D3D12_RESOURCE_STATE_COPY_SOURCE, state);
		ok = FlushUploads(resources);
	}
	for (uint32_t row = 0; ok && row < rows * slices; ++row)
		memcpy(static_cast<unsigned char *>(out) + static_cast<DeviceSize>(row) * rowBytes,
			static_cast<const unsigned char *>(readback.memory.mapped) + static_cast<DeviceSize>(row) * pitch, rowBytes);
	DestroyBuffer(resources, &readback);
	return ok;
}

}  // namespace gfx
#endif  // T6_D3D12
