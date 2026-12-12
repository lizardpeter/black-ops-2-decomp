// enhanced/gfx_vk/vk_context.cpp: command contexts and their constant rings (vk_context.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_context.h"

#include <string.h>

namespace gfxvk {
namespace {

bool AddRingBuffer(CommandContext *context, ConstantRing *ring, VkDeviceSize size)
{
	if (ring->count == RING_MAX_BUFFERS)
		return false;
	BufferDesc desc = {};
	desc.size = size;
	desc.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
	desc.kind = BUFFER_DYNAMIC;
	if (!CreateBuffer(context->resources, &desc, &ring->buffers[ring->count]))
		return false;
	++ring->count;
	return true;
}

}  // namespace

bool CreateContext(CommandContext *context, Device *device, Resources *resources, ContextKind kind, VkDeviceSize ringSize)
{
	memset(context, 0, sizeof(*context));
	context->device = device;
	context->resources = resources;
	context->kind = kind;
	context->ringSize = ringSize != 0 ? ringSize : 4ull << 20;
	context->alignment = device->properties.limits.minUniformBufferOffsetAlignment;
	if (context->alignment == 0)
		context->alignment = 1;
	for (uint32_t slot = 0; slot < FRAME_SLOTS; ++slot)
	{
		VkCommandPoolCreateInfo poolInfo = {};
		poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
		poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
		poolInfo.queueFamilyIndex = device->queueFamily;
		VkCommandBufferAllocateInfo allocateInfo = {};
		allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
		allocateInfo.level = kind == CONTEXT_IMMEDIATE ? VK_COMMAND_BUFFER_LEVEL_PRIMARY : VK_COMMAND_BUFFER_LEVEL_SECONDARY;
		allocateInfo.commandBufferCount = 1;
		if (device->vk.CreateCommandPool(device->handle, &poolInfo, nullptr, &context->pools[slot]) != VK_SUCCESS)
		{
			context->pools[slot] = VK_NULL_HANDLE;
			DestroyContext(context);
			return false;
		}
		allocateInfo.commandPool = context->pools[slot];
		if (device->vk.AllocateCommandBuffers(device->handle, &allocateInfo, &context->commands[slot]) != VK_SUCCESS
			|| !AddRingBuffer(context, &context->rings[slot], context->ringSize))
		{
			DestroyContext(context);
			return false;
		}
	}
	return true;
}

void DestroyContext(CommandContext *context)
{
	Device *device = context->device;
	if (device == nullptr)
		return;
	for (uint32_t slot = 0; slot < FRAME_SLOTS; ++slot)
	{
		ConstantRing *ring = &context->rings[slot];
		for (uint32_t i = 0; i < ring->count; ++i)
			DestroyBuffer(context->resources, &ring->buffers[i]);
		if (context->pools[slot] != VK_NULL_HANDLE)
			device->vk.DestroyCommandPool(device->handle, context->pools[slot], nullptr);  // frees its command buffer
	}
	memset(context, 0, sizeof(*context));
}

VkCommandBuffer BeginContext(CommandContext *context, uint32_t slot, const PassFormats *pass)
{
	if (context->recording || slot >= FRAME_SLOTS)
		return VK_NULL_HANDLE;
	const Device *device = context->device;
	if (device->vk.ResetCommandPool(device->handle, context->pools[slot], 0) != VK_SUCCESS)
		return VK_NULL_HANDLE;
	ConstantRing *ring = &context->rings[slot];
	ring->current = 0;
	ring->used = 0;
	++context->epoch;
	VkCommandBufferBeginInfo begin = {};
	begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	VkCommandBufferInheritanceInfo inheritance = {};
	VkCommandBufferInheritanceRenderingInfo rendering = {};
	if (context->kind == CONTEXT_DEFERRED)
	{
		inheritance.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO;
		begin.pInheritanceInfo = &inheritance;
		if (pass != nullptr)
		{
			if (pass->colorCount > CONTEXT_MAX_COLOR_TARGETS)
				return VK_NULL_HANDLE;
			rendering.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_RENDERING_INFO;
			rendering.colorAttachmentCount = pass->colorCount;
			rendering.pColorAttachmentFormats = pass->colors;
			rendering.depthAttachmentFormat = pass->depth;
			rendering.stencilAttachmentFormat = pass->stencil;
			rendering.rasterizationSamples = pass->samples != 0 ? pass->samples : VK_SAMPLE_COUNT_1_BIT;
			inheritance.pNext = &rendering;
			begin.flags |= VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT;
		}
	}
	VkCommandBuffer commands = context->commands[slot];
	if (device->vk.BeginCommandBuffer(commands, &begin) != VK_SUCCESS)
		return VK_NULL_HANDLE;
	context->slot = slot;
	context->recording = true;
	return commands;
}

bool EndContext(CommandContext *context)
{
	if (!context->recording)
		return false;
	context->recording = false;
	return context->device->vk.EndCommandBuffer(context->commands[context->slot]) == VK_SUCCESS;
}

bool AllocateConstants(CommandContext *context, VkDeviceSize size, Constants *constants)
{
	if (!context->recording || size == 0)
		return false;
	ConstantRing *ring = &context->rings[context->slot];
	for (;;)
	{
		Buffer *buffer = &ring->buffers[ring->current];
		const VkDeviceSize offset = (ring->used + context->alignment - 1) / context->alignment * context->alignment;
		if (offset + size <= buffer->size)
		{
			ring->used = offset + size;
			constants->data = static_cast<unsigned char *>(buffer->memory.mapped) + offset;
			constants->buffer = buffer->handle;
			constants->offset = offset;
			return true;
		}
		// full: the next buffer, made twice as large (and large enough) the first time it is needed
		if (ring->current + 1 == ring->count)
		{
			VkDeviceSize grown = buffer->size * 2;
			while (grown < size)
				grown *= 2;
			if (!AddRingBuffer(context, ring, grown))
				return false;
		}
		++ring->current;
		ring->used = 0;
	}
}

}  // namespace gfxvk
#endif  // T6_VULKAN
