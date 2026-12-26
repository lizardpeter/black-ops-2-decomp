// enhanced/gfx_vk/vk_memory.cpp: device memory for the Vulkan renderer's buffers and images
// (enhanced/include/enhanced/gfx_vk/vk_memory.h).
#ifdef T6_EXPLICIT
#include "enhanced/gfx_vk/vk_memory.h"
#include "enhanced/gfx_vk/vk_lock.h"

#include <string.h>

namespace gfx {
namespace {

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

DeviceSize AlignUp(DeviceSize value, DeviceSize alignment)
{
	return alignment <= 1 ? value : (value + alignment - 1) / alignment * alignment;
}

// A new block of `size` bytes in memory type `type`, as one free range. MEMORY_MAX_BLOCKS when it can't be made.
uint32_t AddBlock(Allocator *allocator, uint32_t type, DeviceSize size, bool dedicated)
{
	uint32_t index = 0;
	while (index < MEMORY_MAX_BLOCKS && allocator->blocks[index].memory != nullptr)
		++index;
	if (index == MEMORY_MAX_BLOCKS)
		return MEMORY_MAX_BLOCKS;
	const uint32_t range = TakeRange(allocator);
	if (range == MEMORY_NO_RANGE)
		return MEMORY_MAX_BLOCKS;
	MemoryBlock *const block = &allocator->blocks[index];
	block->memory = nullptr;
	block->mapped = nullptr;
	if (!MakeMemoryBlock(allocator->device, type, size, &block->memory, &block->mapped))
	{
		block->memory = nullptr;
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
	FreeMemoryBlock(allocator->device, block->memory);
	--allocator->stats.blocks;
	allocator->stats.reserved -= block->size;
	*block = {};
}

// Cuts `size` bytes at `alignment` out of a free range of the block: the first that fits. The padding in front stays
// with the range before it (or becomes a free range of its own at the block's start).
bool AllocateFromBlock(Allocator *allocator, uint32_t blockIndex, DeviceSize size, DeviceSize alignment, Allocation *allocation)
{
	MemoryBlock *const block = &allocator->blocks[blockIndex];
	for (uint32_t index = block->first; index != MEMORY_NO_RANGE; index = allocator->ranges[index].next)
	{
		MemoryRange *range = &allocator->ranges[index];
		if (!range->free)
			continue;
		const DeviceSize start = AlignUp(range->offset, alignment);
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

void InitAllocator(Allocator *allocator, Device *device, DeviceSize blockSize)
{
	// memset, not `*allocator = {}`: the allocator is 1.5 MB, and an unoptimised build makes the value-initialised
	// temporary on the stack first, past the end of the render thread's (Wine hung there probing the stack)
	memset(allocator, 0, sizeof(*allocator));
	allocator->device = device;
	allocator->blockSize = blockSize != 0 ? blockSize : SharedBlockSize(device);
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
		if (allocator->blocks[i].memory != nullptr)
			FreeMemoryBlock(allocator->device, allocator->blocks[i].memory);
	}
	memset(allocator, 0, sizeof(*allocator));  // as in InitAllocator
}

bool Allocate(Allocator *allocator, uint32_t type, DeviceSize size, DeviceSize alignment, Allocation *allocation)
{
	*allocation = {};
	allocation->range = MEMORY_NO_RANGE;
	if (size == 0)
		return false;
	const Lock lock(&allocator->lock);
	// too big to share a block: one of its own, exactly its size
	if (size > allocator->blockSize / 2)
	{
		const uint32_t block = AddBlock(allocator, type, size, true);
		return block != MEMORY_MAX_BLOCKS && AllocateFromBlock(allocator, block, size, 1, allocation);
	}
	for (uint32_t i = 0; i < MEMORY_MAX_BLOCKS; ++i)
	{
		const MemoryBlock *const block = &allocator->blocks[i];
		if (block->memory != nullptr && block->type == type && !block->dedicated &&
			AllocateFromBlock(allocator, i, size, alignment, allocation))
			return true;
	}
	const uint32_t block = AddBlock(allocator, type, allocator->blockSize, false);
	return block != MEMORY_MAX_BLOCKS && AllocateFromBlock(allocator, block, size, alignment, allocation);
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

}  // namespace gfx
#endif  // T6_EXPLICIT
