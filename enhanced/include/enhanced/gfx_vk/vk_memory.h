// enhanced/include/enhanced/gfx_vk/vk_memory.h: device memory for the Vulkan renderer's buffers and images
// (docs/vulkan-renderer.md, "Memory").
//
// A game level is thousands of textures and buffers and a driver allows only a few thousand allocations, so
// resources share blocks: one list of blocks per memory type, each block cut up by a first-fit free list that joins
// neighbours again when they are freed. A request too big to share a block gets one of its own. Host-visible blocks
// stay mapped for their whole life. Freestanding and fixed-size: no allocation of its own beyond the device's.
#pragma once
#ifdef T6_EXPLICIT
#include "enhanced/gfx_vk/vk_device.h"

namespace gfx {

enum : uint32_t { MEMORY_MAX_BLOCKS = 512, MEMORY_MAX_RANGES = 1u << 16, MEMORY_NO_RANGE = 0xFFFFFFFFu };

// Where a resource's memory is. `mapped` is the address of its first byte when the memory is host-visible.
struct Allocation
{
	MemoryHandle memory;
	DeviceSize offset;
	DeviceSize size;
	void *mapped;
	uint32_t range;  // the allocator's own handle, MEMORY_NO_RANGE when there is none
};

struct MemoryBlock
{
	MemoryHandle memory;
	DeviceSize size;
	void *mapped;
	uint32_t type;       // memory type index
	uint32_t first;      // the first range, in address order
	uint32_t used;       // ranges in use
	bool dedicated;      // made for one request
};

// A piece of a block, free or in use; the pieces of a block are a doubly linked list in address order.
struct MemoryRange
{
	DeviceSize offset;
	DeviceSize size;
	uint32_t block;
	uint32_t previous, next;
	bool free;
};

struct MemoryStats
{
	uint32_t blocks;            // device allocations alive
	uint32_t allocations;       // resources holding memory
	DeviceSize reserved;      // bytes taken from the device
	DeviceSize used;          // bytes handed out, alignment padding included
};

struct Allocator
{
	Device *device;
	DeviceSize blockSize;     // the size of a shared block
	volatile int lock;          // loading threads allocate at the same time
	MemoryBlock blocks[MEMORY_MAX_BLOCKS];
	MemoryRange ranges[MEMORY_MAX_RANGES];
	uint32_t freeRange;         // the unused entries of `ranges`, chained through `next`
	MemoryStats stats;
};

// `blockSize` 0 picks 64 MiB, less on a device whose heaps are small.
void InitAllocator(Allocator *allocator, Device *device, DeviceSize blockSize);
// Frees every block, whatever is still allocated from it.
void DestroyAllocator(Allocator *allocator);

// `size` bytes at a multiple of `alignment` in memory of `type`. False when the device is out of memory (or the
// allocator's tables are full).
bool Allocate(Allocator *allocator, uint32_t type, DeviceSize size, DeviceSize alignment, Allocation *allocation);
#ifdef T6_VULKAN
// The same for `requirements`, in a type with all of `flags`. False also when the device has no such type.
bool Allocate(Allocator *allocator, const VkMemoryRequirements *requirements, VkMemoryPropertyFlags flags, Allocation *allocation);
#endif
void Free(Allocator *allocator, Allocation *allocation);

// The API's part: a block of the device's memory, with its address when the CPU can reach it (`mapped`, else null), and
// the size a shared one should have.
bool MakeMemoryBlock(Device *device, uint32_t type, DeviceSize size, MemoryHandle *memory, void **mapped);
void FreeMemoryBlock(Device *device, MemoryHandle memory);
DeviceSize SharedBlockSize(const Device *device);

}  // namespace gfx
#endif  // T6_EXPLICIT
