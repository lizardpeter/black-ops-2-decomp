// enhanced/gfx_vk/vk_resources.cpp: images, buffers and their uploads (vk_resources.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_resources.h"

#include <string.h>

namespace gfx {
namespace {

void Message(const Resources *resources, const char *text)
{
	if (resources->device->host.message != nullptr)
		resources->device->host.message(text);
}

VkDeviceSize AlignUp(VkDeviceSize value, VkDeviceSize alignment)
{
	return (value + alignment - 1) / alignment * alignment;
}

uint32_t Max1(uint32_t value)
{
	return value == 0 ? 1 : value;
}

// The DXGI formats with a Vulkan counterpart (DXGI_FORMAT values, as the engine stores them).
struct FormatEntry
{
	uint8_t dxgi;
	VkFormat format;
	uint8_t blockSize;
	uint8_t bytesPerBlock;
	uint8_t flags;  // FORMAT_*
	Swizzle swizzle;
};

enum : uint8_t { FORMAT_DEPTH = 1, FORMAT_STENCIL = 2, FORMAT_TYPELESS = 4 };

const FormatEntry FORMATS[] = {
	{1, VK_FORMAT_R32G32B32A32_SFLOAT, 1, 16, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{2, VK_FORMAT_R32G32B32A32_SFLOAT, 1, 16, 0, SWIZZLE_IDENTITY},
	{3, VK_FORMAT_R32G32B32A32_UINT, 1, 16, 0, SWIZZLE_IDENTITY},
	{4, VK_FORMAT_R32G32B32A32_SINT, 1, 16, 0, SWIZZLE_IDENTITY},
	{6, VK_FORMAT_R32G32B32_SFLOAT, 1, 12, 0, SWIZZLE_IDENTITY},
	{7, VK_FORMAT_R32G32B32_UINT, 1, 12, 0, SWIZZLE_IDENTITY},
	{8, VK_FORMAT_R32G32B32_SINT, 1, 12, 0, SWIZZLE_IDENTITY},
	{9, VK_FORMAT_R16G16B16A16_SFLOAT, 1, 8, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{10, VK_FORMAT_R16G16B16A16_SFLOAT, 1, 8, 0, SWIZZLE_IDENTITY},
	{11, VK_FORMAT_R16G16B16A16_UNORM, 1, 8, 0, SWIZZLE_IDENTITY},
	{12, VK_FORMAT_R16G16B16A16_UINT, 1, 8, 0, SWIZZLE_IDENTITY},
	{13, VK_FORMAT_R16G16B16A16_SNORM, 1, 8, 0, SWIZZLE_IDENTITY},
	{14, VK_FORMAT_R16G16B16A16_SINT, 1, 8, 0, SWIZZLE_IDENTITY},
	{15, VK_FORMAT_R32G32_SFLOAT, 1, 8, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{16, VK_FORMAT_R32G32_SFLOAT, 1, 8, 0, SWIZZLE_IDENTITY},
	{17, VK_FORMAT_R32G32_UINT, 1, 8, 0, SWIZZLE_IDENTITY},
	{18, VK_FORMAT_R32G32_SINT, 1, 8, 0, SWIZZLE_IDENTITY},
	{19, VK_FORMAT_D32_SFLOAT_S8_UINT, 1, 8, FORMAT_DEPTH | FORMAT_STENCIL | FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{20, VK_FORMAT_D32_SFLOAT_S8_UINT, 1, 8, FORMAT_DEPTH | FORMAT_STENCIL, SWIZZLE_IDENTITY},
	{21, VK_FORMAT_D32_SFLOAT_S8_UINT, 1, 8, FORMAT_DEPTH | FORMAT_STENCIL | FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{23, VK_FORMAT_A2B10G10R10_UNORM_PACK32, 1, 4, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{24, VK_FORMAT_A2B10G10R10_UNORM_PACK32, 1, 4, 0, SWIZZLE_IDENTITY},
	{25, VK_FORMAT_A2B10G10R10_UINT_PACK32, 1, 4, 0, SWIZZLE_IDENTITY},
	{26, VK_FORMAT_B10G11R11_UFLOAT_PACK32, 1, 4, 0, SWIZZLE_IDENTITY},
	{27, VK_FORMAT_R8G8B8A8_UNORM, 1, 4, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{28, VK_FORMAT_R8G8B8A8_UNORM, 1, 4, 0, SWIZZLE_IDENTITY},
	{29, VK_FORMAT_R8G8B8A8_SRGB, 1, 4, 0, SWIZZLE_IDENTITY},
	{30, VK_FORMAT_R8G8B8A8_UINT, 1, 4, 0, SWIZZLE_IDENTITY},
	{31, VK_FORMAT_R8G8B8A8_SNORM, 1, 4, 0, SWIZZLE_IDENTITY},
	{32, VK_FORMAT_R8G8B8A8_SINT, 1, 4, 0, SWIZZLE_IDENTITY},
	{33, VK_FORMAT_R16G16_UNORM, 1, 4, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{34, VK_FORMAT_R16G16_SFLOAT, 1, 4, 0, SWIZZLE_IDENTITY},
	{35, VK_FORMAT_R16G16_UNORM, 1, 4, 0, SWIZZLE_IDENTITY},
	{36, VK_FORMAT_R16G16_UINT, 1, 4, 0, SWIZZLE_IDENTITY},
	{37, VK_FORMAT_R16G16_SNORM, 1, 4, 0, SWIZZLE_IDENTITY},
	{38, VK_FORMAT_R16G16_SINT, 1, 4, 0, SWIZZLE_IDENTITY},
	{39, VK_FORMAT_D32_SFLOAT, 1, 4, FORMAT_DEPTH | FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{40, VK_FORMAT_D32_SFLOAT, 1, 4, FORMAT_DEPTH, SWIZZLE_IDENTITY},
	{41, VK_FORMAT_R32_SFLOAT, 1, 4, 0, SWIZZLE_IDENTITY},
	{42, VK_FORMAT_R32_UINT, 1, 4, 0, SWIZZLE_IDENTITY},
	{43, VK_FORMAT_R32_SINT, 1, 4, 0, SWIZZLE_IDENTITY},
	{44, VK_FORMAT_D24_UNORM_S8_UINT, 1, 4, FORMAT_DEPTH | FORMAT_STENCIL | FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{45, VK_FORMAT_D24_UNORM_S8_UINT, 1, 4, FORMAT_DEPTH | FORMAT_STENCIL, SWIZZLE_IDENTITY},
	{46, VK_FORMAT_D24_UNORM_S8_UINT, 1, 4, FORMAT_DEPTH | FORMAT_STENCIL | FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{48, VK_FORMAT_R8G8_UNORM, 1, 2, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{49, VK_FORMAT_R8G8_UNORM, 1, 2, 0, SWIZZLE_IDENTITY},
	{50, VK_FORMAT_R8G8_UINT, 1, 2, 0, SWIZZLE_IDENTITY},
	{51, VK_FORMAT_R8G8_SNORM, 1, 2, 0, SWIZZLE_IDENTITY},
	{52, VK_FORMAT_R8G8_SINT, 1, 2, 0, SWIZZLE_IDENTITY},
	{53, VK_FORMAT_R16_UNORM, 1, 2, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{54, VK_FORMAT_R16_SFLOAT, 1, 2, 0, SWIZZLE_IDENTITY},
	{55, VK_FORMAT_D16_UNORM, 1, 2, FORMAT_DEPTH, SWIZZLE_IDENTITY},
	{56, VK_FORMAT_R16_UNORM, 1, 2, 0, SWIZZLE_IDENTITY},
	{57, VK_FORMAT_R16_UINT, 1, 2, 0, SWIZZLE_IDENTITY},
	{58, VK_FORMAT_R16_SNORM, 1, 2, 0, SWIZZLE_IDENTITY},
	{59, VK_FORMAT_R16_SINT, 1, 2, 0, SWIZZLE_IDENTITY},
	{60, VK_FORMAT_R8_UNORM, 1, 1, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{61, VK_FORMAT_R8_UNORM, 1, 1, 0, SWIZZLE_IDENTITY},
	{62, VK_FORMAT_R8_UINT, 1, 1, 0, SWIZZLE_IDENTITY},
	{63, VK_FORMAT_R8_SNORM, 1, 1, 0, SWIZZLE_IDENTITY},
	{64, VK_FORMAT_R8_SINT, 1, 1, 0, SWIZZLE_IDENTITY},
	{65, VK_FORMAT_R8_UNORM, 1, 1, 0, SWIZZLE_ALPHA_FROM_RED},
	{70, VK_FORMAT_BC1_RGBA_UNORM_BLOCK, 4, 8, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{71, VK_FORMAT_BC1_RGBA_UNORM_BLOCK, 4, 8, 0, SWIZZLE_IDENTITY},
	{72, VK_FORMAT_BC1_RGBA_SRGB_BLOCK, 4, 8, 0, SWIZZLE_IDENTITY},
	{73, VK_FORMAT_BC2_UNORM_BLOCK, 4, 16, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{74, VK_FORMAT_BC2_UNORM_BLOCK, 4, 16, 0, SWIZZLE_IDENTITY},
	{75, VK_FORMAT_BC2_SRGB_BLOCK, 4, 16, 0, SWIZZLE_IDENTITY},
	{76, VK_FORMAT_BC3_UNORM_BLOCK, 4, 16, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{77, VK_FORMAT_BC3_UNORM_BLOCK, 4, 16, 0, SWIZZLE_IDENTITY},
	{78, VK_FORMAT_BC3_SRGB_BLOCK, 4, 16, 0, SWIZZLE_IDENTITY},
	{79, VK_FORMAT_BC4_UNORM_BLOCK, 4, 8, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{80, VK_FORMAT_BC4_UNORM_BLOCK, 4, 8, 0, SWIZZLE_IDENTITY},
	{81, VK_FORMAT_BC4_SNORM_BLOCK, 4, 8, 0, SWIZZLE_IDENTITY},
	{82, VK_FORMAT_BC5_UNORM_BLOCK, 4, 16, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{83, VK_FORMAT_BC5_UNORM_BLOCK, 4, 16, 0, SWIZZLE_IDENTITY},
	{84, VK_FORMAT_BC5_SNORM_BLOCK, 4, 16, 0, SWIZZLE_IDENTITY},
	// the 16-bit packed formats name their channels from the low bit in DXGI and from the high bit in Vulkan
	{85, VK_FORMAT_R5G6B5_UNORM_PACK16, 1, 2, 0, SWIZZLE_IDENTITY},
	{86, VK_FORMAT_A1R5G5B5_UNORM_PACK16, 1, 2, 0, SWIZZLE_IDENTITY},
	{87, VK_FORMAT_B8G8R8A8_UNORM, 1, 4, 0, SWIZZLE_IDENTITY},
	{88, VK_FORMAT_B8G8R8A8_UNORM, 1, 4, 0, SWIZZLE_ALPHA_ONE},
	{90, VK_FORMAT_B8G8R8A8_UNORM, 1, 4, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{91, VK_FORMAT_B8G8R8A8_SRGB, 1, 4, 0, SWIZZLE_IDENTITY},
	{92, VK_FORMAT_B8G8R8A8_UNORM, 1, 4, FORMAT_TYPELESS, SWIZZLE_ALPHA_ONE},
	{93, VK_FORMAT_B8G8R8A8_SRGB, 1, 4, 0, SWIZZLE_ALPHA_ONE},
	{94, VK_FORMAT_BC6H_UFLOAT_BLOCK, 4, 16, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{95, VK_FORMAT_BC6H_UFLOAT_BLOCK, 4, 16, 0, SWIZZLE_IDENTITY},
	{96, VK_FORMAT_BC6H_SFLOAT_BLOCK, 4, 16, 0, SWIZZLE_IDENTITY},
	{97, VK_FORMAT_BC7_UNORM_BLOCK, 4, 16, FORMAT_TYPELESS, SWIZZLE_IDENTITY},
	{98, VK_FORMAT_BC7_UNORM_BLOCK, 4, 16, 0, SWIZZLE_IDENTITY},
	{99, VK_FORMAT_BC7_SRGB_BLOCK, 4, 16, 0, SWIZZLE_IDENTITY},
	{115, VK_FORMAT_A4R4G4B4_UNORM_PACK16, 1, 2, 0, SWIZZLE_IDENTITY},
};

VkFormatFeatureFlags FeaturesNeeded(uint32_t usage)
{
	VkFormatFeatureFlags needed = 0;
	if (usage & IMAGE_SAMPLED)
		needed |= VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
	if (usage & IMAGE_COLOR_TARGET)
		needed |= VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT;
	if (usage & IMAGE_DEPTH_TARGET)
		needed |= VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT;
	if (usage & IMAGE_STORAGE)
		needed |= VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT;
	return needed;
}

bool Supports(const Device *device, VkFormat format, VkFormatFeatureFlags needed)
{
	VkFormatProperties properties;
	device->vki.GetPhysicalDeviceFormatProperties(device->physical, format, &properties);
	return (properties.optimalTilingFeatures & needed) == needed;
}

VkImageAspectFlags AspectOf(const FormatInfo &info)
{
	if (!info.depth)
		return VK_IMAGE_ASPECT_COLOR_BIT;
	return VK_IMAGE_ASPECT_DEPTH_BIT | (info.stencil ? VK_IMAGE_ASPECT_STENCIL_BIT : 0);
}

VkImageView MakeView(Resources *resources, const Image *image, VkImageViewType type, VkImageAspectFlags aspect, uint32_t mips, Swizzle swizzle)
{
	ImageViewDesc desc = {type, image->format, aspect, 0, mips, swizzle};
	return CreateImageView(resources, image, &desc);
}

// The whole image from one layout to another, with the accesses on either side of the change.
void Transition(Resources *resources, Image *image, VkImageLayout from, VkImageLayout to)
{
	VkImageMemoryBarrier2 barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
	barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
	barrier.srcAccessMask = from == VK_IMAGE_LAYOUT_UNDEFINED ? 0 : VK_ACCESS_2_MEMORY_WRITE_BIT;
	barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
	barrier.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
	barrier.oldLayout = from;
	barrier.newLayout = to;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = image->handle;
	barrier.subresourceRange.aspectMask = image->aspect;
	barrier.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS;
	barrier.subresourceRange.layerCount = VK_REMAINING_ARRAY_LAYERS;
	VkDependencyInfo dependency = {};
	dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
	dependency.imageMemoryBarrierCount = 1;
	dependency.pImageMemoryBarriers = &barrier;
	resources->device->vk.CmdPipelineBarrier2(resources->commands, &dependency);
}

// The layout an image waits in between batches: readable by shaders if it is sampled.
VkImageLayout RestingLayout(const Image *image)
{
	return (image->desc.usage & IMAGE_SAMPLED) ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_GENERAL;
}

bool BeginBatch(Resources *resources)
{
	if (resources->recording)
		return true;
	const Device *device = resources->device;
	if (device->vk.ResetCommandPool(device->handle, resources->pool, 0) != VK_SUCCESS)
		return false;
	VkCommandBufferBeginInfo begin = {};
	begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	if (device->vk.BeginCommandBuffer(resources->commands, &begin) != VK_SUCCESS)
		return false;
	resources->recording = true;
	resources->stagingUsed = 0;
	return true;
}

// Room for `size` bytes at `alignment` in the staging buffer, flushing the batch first if it is full. UINT64_MAX when
// the request is bigger than the whole buffer.
VkDeviceSize ReserveStaging(Resources *resources, VkDeviceSize size, VkDeviceSize alignment)
{
	if (size > resources->staging.size)
		return UINT64_MAX;
	VkDeviceSize offset = AlignUp(resources->stagingUsed, alignment);
	if (offset + size > resources->staging.size)
	{
		if (!FlushUploads(resources))
			return UINT64_MAX;
		offset = 0;
	}
	if (!BeginBatch(resources))
		return UINT64_MAX;
	resources->stagingUsed = offset + size;
	return offset;
}

// Puts an image in the batch: it moves to TRANSFER_DST once, and back when the batch is submitted.
bool AddPending(Resources *resources, Image *image)
{
	if (image->pending)
		return true;
	if (resources->pendingCount == RESOURCES_MAX_PENDING && !FlushUploads(resources))
		return false;
	if (!BeginBatch(resources))
		return false;
	Transition(resources, image, image->layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
	image->layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	image->pending = true;
	resources->pending[resources->pendingCount++] = image;
	return true;
}

// The least common multiple of 16 and a block's size: staging offsets must be a multiple of both 4 and the block.
VkDeviceSize StagingAlignment(const Image *image)
{
	VkDeviceSize alignment = 16;
	while (alignment % image->info.bytesPerBlock != 0)
		alignment += 16;
	return alignment;
}

}  // namespace

bool DescribeDxgiFormat(uint32_t dxgiFormat, FormatInfo *info)
{
	for (const FormatEntry &entry : FORMATS)
	{
		if (entry.dxgi != dxgiFormat)
			continue;
		info->format = entry.format;
		info->blockSize = entry.blockSize;
		info->bytesPerBlock = entry.bytesPerBlock;
		info->depth = (entry.flags & FORMAT_DEPTH) != 0;
		info->stencil = (entry.flags & FORMAT_STENCIL) != 0;
		info->typeless = (entry.flags & FORMAT_TYPELESS) != 0;
		info->swizzle = entry.swizzle;
		return true;
	}
	memset(info, 0, sizeof(*info));
	return false;
}

bool InitResources(Resources *resources, Device *device, Allocator *allocator, VkDeviceSize stagingSize)
{
	memset(resources, 0, sizeof(*resources));
	resources->device = device;
	resources->allocator = allocator;
	VkCommandPoolCreateInfo poolInfo = {};
	poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
	poolInfo.queueFamilyIndex = device->queueFamily;
	if (device->vk.CreateCommandPool(device->handle, &poolInfo, nullptr, &resources->pool) != VK_SUCCESS)
		return false;
	VkCommandBufferAllocateInfo allocateInfo = {};
	allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	allocateInfo.commandPool = resources->pool;
	allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	allocateInfo.commandBufferCount = 1;
	VkFenceCreateInfo fenceInfo = {};
	fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	BufferDesc staging = {};
	staging.size = stagingSize != 0 ? stagingSize : 32ull << 20;
	staging.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
	staging.kind = BUFFER_STAGING;
	if (device->vk.AllocateCommandBuffers(device->handle, &allocateInfo, &resources->commands) != VK_SUCCESS
		|| device->vk.CreateFence(device->handle, &fenceInfo, nullptr, &resources->fence) != VK_SUCCESS
		|| !CreateBuffer(resources, &staging, &resources->staging))
	{
		DestroyResources(resources);
		return false;
	}
	return true;
}

void DestroyResources(Resources *resources)
{
	Device *device = resources->device;
	if (device == nullptr)
		return;
	{
		RecursiveLock lock(&resources->lock);
		FlushUploads(resources);
		if (resources->staging.handle != VK_NULL_HANDLE)
			DestroyBuffer(resources, &resources->staging);
		if (resources->fence != VK_NULL_HANDLE)
			device->vk.DestroyFence(device->handle, resources->fence, nullptr);
		if (resources->pool != VK_NULL_HANDLE)
			device->vk.DestroyCommandPool(device->handle, resources->pool, nullptr);
	}
	memset(resources, 0, sizeof(*resources));  // the lock too: nothing may use the resources from here on
}

bool CreateBuffer(Resources *resources, const BufferDesc *desc, Buffer *buffer)
{
	RecursiveLock lock(&resources->lock);
	memset(buffer, 0, sizeof(*buffer));
	const Device *device = resources->device;
	VkBufferCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	info.size = desc->size;
	info.usage = desc->usage;
	switch (desc->kind)
	{
	case BUFFER_STATIC: info.usage |= VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT; break;
	case BUFFER_DYNAMIC: break;
	case BUFFER_STAGING: info.usage |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT; break;
	case BUFFER_READBACK: info.usage |= VK_BUFFER_USAGE_TRANSFER_DST_BIT; break;
	}
	info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	if (desc->size == 0 || device->vk.CreateBuffer(device->handle, &info, nullptr, &buffer->handle) != VK_SUCCESS)
	{
		buffer->handle = VK_NULL_HANDLE;
		return false;
	}
	VkMemoryRequirements requirements;
	device->vk.GetBufferMemoryRequirements(device->handle, buffer->handle, &requirements);
	// the memory each kind wants, best first
	const VkMemoryPropertyFlags HOST = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
	VkMemoryPropertyFlags choices[2] = {0, 0};
	switch (desc->kind)
	{
	case BUFFER_STATIC: choices[0] = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT; break;
	case BUFFER_DYNAMIC: choices[0] = HOST | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT; choices[1] = HOST; break;
	case BUFFER_STAGING: choices[0] = HOST; break;
	case BUFFER_READBACK: choices[0] = HOST | VK_MEMORY_PROPERTY_HOST_CACHED_BIT; choices[1] = HOST; break;
	}
	bool allocated = false;
	for (VkMemoryPropertyFlags flags : choices)
	{
		if (flags != 0 && Allocate(resources->allocator, &requirements, flags, &buffer->memory))
		{
			allocated = true;
			break;
		}
	}
	if (!allocated || device->vk.BindBufferMemory(device->handle, buffer->handle, buffer->memory.memory, buffer->memory.offset) != VK_SUCCESS)
	{
		if (allocated)
			Free(resources->allocator, &buffer->memory);
		device->vk.DestroyBuffer(device->handle, buffer->handle, nullptr);
		memset(buffer, 0, sizeof(*buffer));
		Message(resources, "Vulkan: out of memory for a buffer");
		return false;
	}
	buffer->size = desc->size;
	buffer->kind = desc->kind;
	return true;
}

void DestroyBuffer(Resources *resources, Buffer *buffer)
{
	RecursiveLock lock(&resources->lock);
	if (buffer->handle == VK_NULL_HANDLE)
		return;
	if (resources->recording && buffer->kind == BUFFER_STATIC)
		FlushUploads(resources);  // a copy into it may be recorded
	resources->device->vk.DestroyBuffer(resources->device->handle, buffer->handle, nullptr);
	Free(resources->allocator, &buffer->memory);
	memset(buffer, 0, sizeof(*buffer));
}

VkImageView CreateImageView(Resources *resources, const Image *image, const ImageViewDesc *desc)
{
	RecursiveLock lock(&resources->lock);
	VkImageViewCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	info.image = image->handle;
	info.viewType = desc->type;
	info.format = desc->format;
	info.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
	info.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
	info.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
	info.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
	if (desc->swizzle == SWIZZLE_ALPHA_FROM_RED)
	{
		info.components.r = VK_COMPONENT_SWIZZLE_ZERO;
		info.components.g = VK_COMPONENT_SWIZZLE_ZERO;
		info.components.b = VK_COMPONENT_SWIZZLE_ZERO;
		info.components.a = VK_COMPONENT_SWIZZLE_R;
	}
	else if (desc->swizzle == SWIZZLE_ALPHA_ONE)
	{
		info.components.a = VK_COMPONENT_SWIZZLE_ONE;
	}
	info.subresourceRange.aspectMask = desc->aspect;
	info.subresourceRange.baseMipLevel = desc->baseMip;
	info.subresourceRange.levelCount = desc->mips;
	info.subresourceRange.layerCount = image->layers;
	VkImageView view = VK_NULL_HANDLE;
	if (resources->device->vk.CreateImageView(resources->device->handle, &info, nullptr, &view) != VK_SUCCESS)
		return VK_NULL_HANDLE;
	return view;
}

bool CreateImage(Resources *resources, const ImageDesc *desc, Image *image)
{
	RecursiveLock lock(&resources->lock);
	memset(image, 0, sizeof(*image));
	const Device *device = resources->device;
	if (!DescribeDxgiFormat(desc->dxgiFormat, &image->info))
	{
		Message(resources, "Vulkan: an image format with no Vulkan equivalent");
		return false;
	}
	image->desc = *desc;
	image->format = image->info.format;
	const VkFormatFeatureFlags needed = FeaturesNeeded(desc->usage) | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
	if (!Supports(device, image->format, needed))
	{
		// D24_UNORM_S8_UINT is missing on some GPUs (AMD's): D32_SFLOAT_S8_UINT holds the same depth and stencil
		if (image->format == VK_FORMAT_D24_UNORM_S8_UINT && Supports(device, VK_FORMAT_D32_SFLOAT_S8_UINT, needed))
			image->format = VK_FORMAT_D32_SFLOAT_S8_UINT;
		else
		{
			Message(resources, "Vulkan: an image format this device can't use that way");
			return false;
		}
	}
	image->aspect = AspectOf(image->info);
	image->layers = desc->type == IMAGE_CUBE ? 6 : 1;
	VkImageCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	info.flags = (desc->type == IMAGE_CUBE ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0)
		| (image->info.typeless && !image->info.depth ? VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT : 0);
	info.imageType = desc->type == IMAGE_3D ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
	info.format = image->format;
	info.extent.width = Max1(desc->width);
	info.extent.height = Max1(desc->height);
	info.extent.depth = desc->type == IMAGE_3D ? Max1(desc->depth) : 1;
	info.mipLevels = Max1(desc->mips);
	info.arrayLayers = image->layers;
	info.samples = static_cast<VkSampleCountFlagBits>(Max1(desc->samples));
	info.tiling = VK_IMAGE_TILING_OPTIMAL;
	info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
	if (desc->usage & IMAGE_SAMPLED)
		info.usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
	if (desc->usage & IMAGE_COLOR_TARGET)
		info.usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	if (desc->usage & IMAGE_DEPTH_TARGET)
		info.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
	if (desc->usage & IMAGE_STORAGE)
		info.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
	info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	image->desc.width = info.extent.width;
	image->desc.height = info.extent.height;
	image->desc.depth = info.extent.depth;
	image->desc.mips = info.mipLevels;
	image->desc.samples = info.samples;
	if (device->vk.CreateImage(device->handle, &info, nullptr, &image->handle) != VK_SUCCESS)
	{
		image->handle = VK_NULL_HANDLE;
		Message(resources, "Vulkan: an image could not be created");
		return false;
	}
	VkMemoryRequirements requirements;
	device->vk.GetImageMemoryRequirements(device->handle, image->handle, &requirements);
	if (!Allocate(resources->allocator, &requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &image->memory))
	{
		device->vk.DestroyImage(device->handle, image->handle, nullptr);
		memset(image, 0, sizeof(*image));
		Message(resources, "Vulkan: out of memory for an image");
		return false;
	}
	if (device->vk.BindImageMemory(device->handle, image->handle, image->memory.memory, image->memory.offset) != VK_SUCCESS)
	{
		DestroyImage(resources, image);
		return false;
	}
	const VkImageViewType viewType = desc->type == IMAGE_CUBE ? VK_IMAGE_VIEW_TYPE_CUBE
		: desc->type == IMAGE_3D ? VK_IMAGE_VIEW_TYPE_3D : VK_IMAGE_VIEW_TYPE_2D;
	if (desc->usage & (IMAGE_SAMPLED | IMAGE_STORAGE))
	{
		// shaders see a depth-stencil image's depth
		const VkImageAspectFlags sampled = image->info.depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
		image->view = MakeView(resources, image, viewType, sampled, image->desc.mips, image->info.swizzle);
		if (image->view == VK_NULL_HANDLE)
		{
			DestroyImage(resources, image);
			return false;
		}
	}
	if (desc->usage & (IMAGE_COLOR_TARGET | IMAGE_DEPTH_TARGET))
	{
		// attachments take no swizzle; a cube is drawn to as six layers
		image->targetView = MakeView(resources, image, desc->type == IMAGE_CUBE ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : viewType,
			image->aspect, 1, SWIZZLE_IDENTITY);
		if (image->targetView == VK_NULL_HANDLE)
		{
			DestroyImage(resources, image);
			return false;
		}
	}
	image->layout = VK_IMAGE_LAYOUT_UNDEFINED;
	return true;
}

void DestroyImage(Resources *resources, Image *image)
{
	RecursiveLock lock(&resources->lock);
	if (image->handle == VK_NULL_HANDLE)
		return;
	if (image->pending)
		FlushUploads(resources);
	const Device *device = resources->device;
	if (image->owner != nullptr)
	{
		// a view of another image: the image and its memory are the owner's
		if (image->view != VK_NULL_HANDLE)
			device->vk.DestroyImageView(device->handle, image->view, nullptr);
		memset(image, 0, sizeof(*image));
		return;
	}
	if (image->view != VK_NULL_HANDLE)
		device->vk.DestroyImageView(device->handle, image->view, nullptr);
	if (image->targetView != VK_NULL_HANDLE)
		device->vk.DestroyImageView(device->handle, image->targetView, nullptr);
	device->vk.DestroyImage(device->handle, image->handle, nullptr);
	if (image->memory.memory != VK_NULL_HANDLE)
		Free(resources->allocator, &image->memory);
	memset(image, 0, sizeof(*image));
}

bool UploadBuffer(Resources *resources, Buffer *buffer, VkDeviceSize offset, const void *data, VkDeviceSize size)
{
	RecursiveLock lock(&resources->lock);
	if (offset > buffer->size || size > buffer->size - offset)
		return false;
	// a static buffer is written in queue order (the GPU may still be reading it, as with UpdateSubresource), even
	// where its memory is host-visible (an integrated GPU, Resizable BAR); the others are the CPU's to write
	if (buffer->kind != BUFFER_STATIC)
	{
		if (buffer->memory.mapped == nullptr)
			return false;
		memcpy(static_cast<unsigned char *>(buffer->memory.mapped) + offset, data, size);
		return true;
	}
	// through staging, as many pieces as it takes
	const unsigned char *source = static_cast<const unsigned char *>(data);
	while (size != 0)
	{
		VkDeviceSize piece = size < resources->staging.size ? size : resources->staging.size;
		const VkDeviceSize at = ReserveStaging(resources, piece, 16);
		if (at == UINT64_MAX)
			return false;
		memcpy(static_cast<unsigned char *>(resources->staging.memory.mapped) + at, source, piece);
		VkBufferCopy region = {};
		region.srcOffset = at;
		region.dstOffset = offset;
		region.size = piece;
		resources->device->vk.CmdCopyBuffer(resources->commands, resources->staging.handle, buffer->handle, 1, &region);
		source += piece;
		offset += piece;
		size -= piece;
	}
	return true;
}

bool CopyBuffer(Resources *resources, Buffer *from, VkDeviceSize fromOffset, Buffer *to, VkDeviceSize toOffset, VkDeviceSize size)
{
	RecursiveLock lock(&resources->lock);
	if (fromOffset > from->size || size > from->size - fromOffset || toOffset > to->size || size > to->size - toOffset)
		return false;
	if (!BeginBatch(resources))
		return false;
	// the uploads recorded before it have written their buffers
	VkMemoryBarrier2 barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
	barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
	barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
	barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
	barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT;
	VkDependencyInfo dependency = {};
	dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
	dependency.memoryBarrierCount = 1;
	dependency.pMemoryBarriers = &barrier;
	resources->device->vk.CmdPipelineBarrier2(resources->commands, &dependency);
	VkBufferCopy region = {};
	region.srcOffset = fromOffset;
	region.dstOffset = toOffset;
	region.size = size;
	resources->device->vk.CmdCopyBuffer(resources->commands, from->handle, to->handle, 1, &region);
	return true;
}

void SubresourceSize(const Image *image, uint32_t mip, uint32_t *rowBytes, uint32_t *rows, uint32_t *slices)
{
	const uint32_t block = image->info.blockSize;
	const uint32_t width = Max1(image->desc.width >> mip);
	const uint32_t height = Max1(image->desc.height >> mip);
	*rowBytes = (width + block - 1) / block * image->info.bytesPerBlock;
	*rows = (height + block - 1) / block;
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
	const uint32_t width = Max1(image->desc.width >> mip);
	const uint32_t height = Max1(image->desc.height >> mip);
	const VkDeviceSize alignment = StagingAlignment(image);
	const unsigned char *source = static_cast<const unsigned char *>(data);
	for (uint32_t slice = 0; slice < slices; ++slice)
	{
		uint32_t row = 0;
		while (row < rows)
		{
			// the image joins the batch first (that may flush a full batch), then takes as many rows of blocks as
			// fit; when none do, the batch is flushed and the image joins the next one
			if (!AddPending(resources, image))
				return false;
			const VkDeviceSize at = AlignUp(resources->stagingUsed, alignment);
			const VkDeviceSize free = at < resources->staging.size ? resources->staging.size - at : 0;
			uint32_t count = rows - row;
			if (static_cast<VkDeviceSize>(count) * rowBytes > free)
			{
				count = static_cast<uint32_t>(free / rowBytes);
				if (count == 0)
				{
					if (static_cast<VkDeviceSize>(rowBytes) > resources->staging.size || !FlushUploads(resources))
						return false;
					continue;
				}
			}
			resources->stagingUsed = at + static_cast<VkDeviceSize>(count) * rowBytes;
			unsigned char *target = static_cast<unsigned char *>(resources->staging.memory.mapped) + at;
			for (uint32_t i = 0; i < count; ++i)
				memcpy(target + static_cast<VkDeviceSize>(i) * rowBytes, source + static_cast<VkDeviceSize>(slice) * slicePitch
					+ static_cast<VkDeviceSize>(row + i) * rowPitch, rowBytes);
			VkBufferImageCopy region = {};
			region.bufferOffset = at;
			region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			region.imageSubresource.mipLevel = mip;
			region.imageSubresource.baseArrayLayer = layer;
			region.imageSubresource.layerCount = 1;
			region.imageOffset.y = static_cast<int32_t>(row * block);
			region.imageOffset.z = static_cast<int32_t>(slice);
			region.imageExtent.width = width;
			const uint32_t bottom = (row + count) * block;
			region.imageExtent.height = (bottom < height ? bottom : height) - row * block;
			region.imageExtent.depth = 1;
			resources->device->vk.CmdCopyBufferToImage(resources->commands, resources->staging.handle, image->handle,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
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
	const Device *device = resources->device;
	for (uint32_t i = 0; i < resources->pendingCount; ++i)
	{
		Image *image = resources->pending[i];
		Transition(resources, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, RestingLayout(image));
		image->layout = RestingLayout(image);
		image->pending = false;
	}
	resources->pendingCount = 0;
	resources->recording = false;
	resources->stagingUsed = 0;
	if (device->vk.EndCommandBuffer(resources->commands) != VK_SUCCESS)
		return false;
	VkSubmitInfo submit = {};
	submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &resources->commands;
	if (SubmitToQueue(device, 1, &submit, resources->fence) != VK_SUCCESS)
		return false;
	const bool waited = device->vk.WaitForFences(device->handle, 1, &resources->fence, VK_TRUE, UINT64_MAX) == VK_SUCCESS;
	device->vk.ResetFences(device->handle, 1, &resources->fence);
	return waited;
}

bool ReadImage(Resources *resources, Image *image, uint32_t mip, uint32_t layer, void *out)
{
	RecursiveLock lock(&resources->lock);
	if (mip >= image->desc.mips || layer >= image->layers || image->info.depth || image->desc.samples != 1)
		return false;
	if (!FlushUploads(resources))
		return false;
	uint32_t rowBytes, rows, slices;
	SubresourceSize(image, mip, &rowBytes, &rows, &slices);
	const VkDeviceSize size = static_cast<VkDeviceSize>(rowBytes) * rows * slices;
	BufferDesc desc = {};
	desc.size = size;
	desc.kind = BUFFER_READBACK;
	Buffer readback;
	if (!CreateBuffer(resources, &desc, &readback))
		return false;
	bool ok = BeginBatch(resources);
	if (ok)
	{
		const VkImageLayout resting = image->layout;
		Transition(resources, image, resting, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
		VkBufferImageCopy region = {};
		region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		region.imageSubresource.mipLevel = mip;
		region.imageSubresource.baseArrayLayer = layer;
		region.imageSubresource.layerCount = 1;
		region.imageExtent.width = Max1(image->desc.width >> mip);
		region.imageExtent.height = Max1(image->desc.height >> mip);
		region.imageExtent.depth = slices;
		resources->device->vk.CmdCopyImageToBuffer(resources->commands, image->handle, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.handle, 1, &region);
		// a never-written image stays undefined: there is nothing to keep
		const VkImageLayout after = resting == VK_IMAGE_LAYOUT_UNDEFINED ? RestingLayout(image) : resting;
		Transition(resources, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, after);
		image->layout = after;
		ok = FlushUploads(resources);
	}
	if (ok)
		memcpy(out, readback.memory.mapped, size);
	DestroyBuffer(resources, &readback);
	return ok;
}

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

}  // namespace gfx
#endif  // T6_VULKAN
