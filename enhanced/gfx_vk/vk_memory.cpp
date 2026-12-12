// enhanced/gfx_vk/vk_memory.cpp: device memory for the Vulkan renderer's buffers and images
// (enhanced/include/enhanced/gfx_vk/vk_memory.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_memory.h"

#include <string.h>

namespace gfxvk {
namespace {

const VkDeviceSize DEFAULT_BLOCK_SIZE = 64ull << 20;

struct Lock
{
	volatile int *flag;
	explicit Lock(volatile int *f) : flag(f)
	{
		// held for a list walk at most
		while (__atomic_exchange_n(flag, 1, __ATOMIC_ACQUIRE) != 0)
		{
			while (__atomic_load_n(flag, __ATOMIC_RELAXED) != 0)
				__builtin_ia32_pause();
		}
	}
	~Lock() { __atomic_store_n(flag, 0, __ATOMIC_RELEASE); }
};

uint32_t TakeRange(Allocator *allocator)
{
	const uint32_t index = allocator->freeRange;
	if (index != MEMORY_NO_RANGE)
		allocator->freeRange = allocator->ranges[index].next;
	return index;
}

void ReturnRange(Allocator *allocator, uint32_t index)
{
	allocator->ranges[index].next = allocator->freeRange;
	allocator->freeRange = index;
}

VkDeviceSize AlignUp(VkDeviceSize value, VkDeviceSize alignment)
{
	return alignment <= 1 ? value : (value + alignment - 1) / alignment * alignment;
}

// A new block of `size` bytes in memory type `type`, as one free range. MEMORY_MAX_BLOCKS when it can't be made.
uint32_t AddBlock(Allocator *allocator, uint32_t type, VkDeviceSize size, bool dedicated)
{
	uint32_t index = 0;
	while (index < MEMORY_MAX_BLOCKS && allocator->blocks[index].memory != VK_NULL_HANDLE)
		++index;
	if (index == MEMORY_MAX_BLOCKS)
		return MEMORY_MAX_BLOCKS;
	const uint32_t range = TakeRange(allocator);
	if (range == MEMORY_NO_RANGE)
		return MEMORY_MAX_BLOCKS;
	Device *const device = allocator->device;
	VkMemoryAllocateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	info.allocationSize = size;
	info.memoryTypeIndex = type;
	MemoryBlock *const block = &allocator->blocks[index];
	if (device->vk.AllocateMemory(device->handle, &info, nullptr, &block->memory) != VK_SUCCESS)
	{
		block->memory = VK_NULL_HANDLE;
		ReturnRange(allocator, range);
		return MEMORY_MAX_BLOCKS;
	}
	block->mapped = nullptr;
	if ((device->memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0 &&
		device->vk.MapMemory(device->handle, block->memory, 0, VK_WHOLE_SIZE, 0, &block->mapped) != VK_SUCCESS)
	{
		device->vk.FreeMemory(device->handle, block->memory, nullptr);
		block->memory = VK_NULL_HANDLE;
		ReturnRange(allocator, range);
		return MEMORY_MAX_BLOCKS;
	}
	block->size = size;
	block->type = type;
	block->first = range;
	block->used = 0;
	block->dedicated = dedicated;
	allocator->ranges[range] = {0, size, index, MEMORY_NO_RANGE, MEMORY_NO_RANGE, true};
	++allocator->stats.blocks;
	allocator->stats.reserved += size;
	return index;
}

void RemoveBlock(Allocator *allocator, uint32_t index)
{
	MemoryBlock *const block = &allocator->blocks[index];
	for (uint32_t range = block->first; range != MEMORY_NO_RANGE;)
	{
		const uint32_t next = allocator->ranges[range].next;
		ReturnRange(allocator, range);
		range = next;
	}
	// freeing mapped memory unmaps it
	allocator->device->vk.FreeMemory(allocator->device->handle, block->memory, nullptr);
	--allocator->stats.blocks;
	allocator->stats.reserved -= block->size;
	*block = {};
}

// Cuts `size` bytes at `alignment` out of a free range of the block: the first that fits. The padding in front stays
// with the range before it (or becomes a free range of its own at the block's start).
bool AllocateFromBlock(Allocator *allocator, uint32_t blockIndex, VkDeviceSize size, VkDeviceSize alignment, Allocation *allocation)
{
	MemoryBlock *const block = &allocator->blocks[blockIndex];
	for (uint32_t index = block->first; index != MEMORY_NO_RANGE; index = allocator->ranges[index].next)
	{
		MemoryRange *range = &allocator->ranges[index];
		if (!range->free)
			continue;
		const VkDeviceSize start = AlignUp(range->offset, alignment);
		if (start + size > range->offset + range->size || start + size < start)
			continue;
		uint32_t chosen = index;
		if (start != range->offset)
		{
			// the padding stays free, in front
			chosen = TakeRange(allocator);
			if (chosen == MEMORY_NO_RANGE)
				return false;
			range = &allocator->ranges[index];
			MemoryRange *const tail = &allocator->ranges[chosen];
			*tail = {start, range->offset + range->size - start, blockIndex, index, range->next, true};
			if (range->next != MEMORY_NO_RANGE)
				allocator->ranges[range->next].previous = chosen;
			range->next = chosen;
			range->size = start - range->offset;
		}
		MemoryRange *const taken = &allocator->ranges[chosen];
		if (taken->size > size)
		{
			// and what is left behind it
			const uint32_t rest = TakeRange(allocator);
			if (rest != MEMORY_NO_RANGE)
			{
				allocator->ranges[rest] = {taken->offset + size, taken->size - size, blockIndex, chosen, taken->next, true};
				if (taken->next != MEMORY_NO_RANGE)
					allocator->ranges[taken->next].previous = rest;
				taken->next = rest;
				taken->size = size;
			}
			// with the table full the allocation keeps the whole range: wasteful, never wrong
		}
		taken->free = false;
		++block->used;
		++allocator->stats.allocations;
		allocator->stats.used += taken->size;
		allocation->memory = block->memory;
		allocation->offset = taken->offset;
		allocation->size = taken->size;
		allocation->mapped = block->mapped != nullptr ? static_cast<uint8_t *>(block->mapped) + taken->offset : nullptr;
		allocation->range = chosen;
		return true;
	}
	return false;
}

}  // namespace

void InitAllocator(Allocator *allocator, Device *device, VkDeviceSize blockSize)
{
	// memset, not `*allocator = {}`: the allocator is 1.5 MB, and an unoptimised build makes the value-initialised
	// temporary on the stack first, past the end of the render thread's (Wine hung there probing the stack)
	memset(allocator, 0, sizeof(*allocator));
	allocator->device = device;
	if (blockSize == 0)
	{
		// a block is at most an eighth of the smallest heap, so a small heap still holds several
		blockSize = DEFAULT_BLOCK_SIZE;
		for (uint32_t i = 0; i < device->memory.memoryHeapCount; ++i)
		{
			if (device->memory.memoryHeaps[i].size / 8 < blockSize)
				blockSize = device->memory.memoryHeaps[i].size / 8;
		}
		if (blockSize < (1ull << 20))
			blockSize = 1ull << 20;
	}
	allocator->blockSize = blockSize;
	for (uint32_t i = 0; i < MEMORY_MAX_RANGES; ++i)
		allocator->ranges[i].next = i + 1 < MEMORY_MAX_RANGES ? i + 1 : MEMORY_NO_RANGE;
	allocator->freeRange = 0;
}

void DestroyAllocator(Allocator *allocator)
{
	if (allocator->device == nullptr)
		return;
	for (uint32_t i = 0; i < MEMORY_MAX_BLOCKS; ++i)
	{
		if (allocator->blocks[i].memory != VK_NULL_HANDLE)
			allocator->device->vk.FreeMemory(allocator->device->handle, allocator->blocks[i].memory, nullptr);
	}
	memset(allocator, 0, sizeof(*allocator));  // as in InitAllocator
}

bool Allocate(Allocator *allocator, const VkMemoryRequirements *requirements, VkMemoryPropertyFlags flags, Allocation *allocation)
{
	*allocation = {};
	allocation->range = MEMORY_NO_RANGE;
	const uint32_t type = FindMemoryType(allocator->device, requirements->memoryTypeBits, flags);
	if (type == UINT32_MAX || requirements->size == 0)
		return false;
	const Lock lock(&allocator->lock);
	// too big to share a block: one of its own, exactly its size
	if (requirements->size > allocator->blockSize / 2)
	{
		const uint32_t block = AddBlock(allocator, type, requirements->size, true);
		return block != MEMORY_MAX_BLOCKS && AllocateFromBlock(allocator, block, requirements->size, 1, allocation);
	}
	for (uint32_t i = 0; i < MEMORY_MAX_BLOCKS; ++i)
	{
		const MemoryBlock *const block = &allocator->blocks[i];
		if (block->memory != VK_NULL_HANDLE && block->type == type && !block->dedicated &&
			AllocateFromBlock(allocator, i, requirements->size, requirements->alignment, allocation))
			return true;
	}
	const uint32_t block = AddBlock(allocator, type, allocator->blockSize, false);
	return block != MEMORY_MAX_BLOCKS && AllocateFromBlock(allocator, block, requirements->size, requirements->alignment, allocation);
}

void Free(Allocator *allocator, Allocation *allocation)
{
	if (allocation->range == MEMORY_NO_RANGE)
		return;
	const Lock lock(&allocator->lock);
	uint32_t index = allocation->range;
	MemoryRange *range = &allocator->ranges[index];
	const uint32_t blockIndex = range->block;
	MemoryBlock *const block = &allocator->blocks[blockIndex];
	range->free = true;
	--block->used;
	--allocator->stats.allocations;
	allocator->stats.used -= range->size;
	*allocation = {};
	allocation->range = MEMORY_NO_RANGE;
	if (block->used == 0)
	{
		// an empty block goes back to the device: the engine's streaming budget is the device's to reuse
		RemoveBlock(allocator, blockIndex);
		return;
	}
	// joined with a free neighbour on either side
	if (range->next != MEMORY_NO_RANGE && allocator->ranges[range->next].free)
	{
		const uint32_t next = range->next;
		range->size += allocator->ranges[next].size;
		range->next = allocator->ranges[next].next;
		if (range->next != MEMORY_NO_RANGE)
			allocator->ranges[range->next].previous = index;
		ReturnRange(allocator, next);
	}
	if (range->previous != MEMORY_NO_RANGE && allocator->ranges[range->previous].free)
	{
		MemoryRange *const previous = &allocator->ranges[range->previous];
		previous->size += range->size;
		previous->next = range->next;
		if (range->next != MEMORY_NO_RANGE)
			allocator->ranges[range->next].previous = range->previous;
		ReturnRange(allocator, index);
	}
}

}  // namespace gfxvk
#endif  // T6_VULKAN
