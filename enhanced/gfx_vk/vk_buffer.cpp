// enhanced/gfx_vk/vk_buffer.cpp: the engine's vertex and index buffers (vk_buffer.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_buffer.h"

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

// A copy can be written in `frame` if it was never taken, or was last taken two or more frames ago (those frames have
// left the GPU once the current one began). Frame numbers wrap: compared by difference.
bool CopyFree(const EngineBuffer *buffer, uint32_t region, uint32_t frame)
{
	return !buffer->regionTaken[region]
		|| static_cast<int32_t>(frame - buffer->regionFrame[region]) >= static_cast<int32_t>(FRAME_SLOTS);
}

void GiveBack(BufferStore *store, EngineBuffer *buffer)
{
	DestroyBuffer(store->resources, &buffer->buffer);
	memset(buffer, 0, sizeof(*buffer));
	store->freeBuffers[store->freeCount++] = static_cast<uint32_t>(buffer - store->buffers);
}

}  // namespace

void InitBufferStore(BufferStore *store, Resources *resources)
{
	memset(store, 0, sizeof(*store));
	store->resources = resources;
	for (uint32_t i = 0; i < BUFFER_POOL_SIZE; ++i)
		store->freeBuffers[i] = BUFFER_POOL_SIZE - 1 - i;
	store->freeCount = BUFFER_POOL_SIZE;
}

void DestroyBufferStore(BufferStore *store)
{
	if (store->resources == nullptr)
		return;
	Lock lock(&store->lock);
	FlushUploads(store->resources);
	for (uint32_t i = 0; i < BUFFER_POOL_SIZE; ++i)
		if (store->buffers[i].buffer.handle != VK_NULL_HANDLE)
			DestroyBuffer(store->resources, &store->buffers[i].buffer);
	store->resources = nullptr;
}

EngineBuffer *CreateEngineBuffer(BufferStore *store, uint32_t size, EngineBufferUse use, bool dynamic, const void *initial)
{
	if (size == 0 || (!dynamic && initial == nullptr))
		return nullptr;
	Lock lock(&store->lock);
	if (store->freeCount == 0)
		return nullptr;
	EngineBuffer *buffer = &store->buffers[store->freeBuffers[store->freeCount - 1]];
	memset(buffer, 0, sizeof(*buffer));
	buffer->size = size;
	buffer->regions = dynamic ? DYNAMIC_REGIONS : 1;
	buffer->use = use;
	buffer->dynamic = dynamic;
	BufferDesc desc = {};
	desc.size = static_cast<VkDeviceSize>(size) * buffer->regions;
	desc.usage = use == ENGINE_INDEX_BUFFER ? VK_BUFFER_USAGE_INDEX_BUFFER_BIT : VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
	desc.kind = dynamic ? BUFFER_DYNAMIC : BUFFER_STATIC;
	if (!CreateBuffer(store->resources, &desc, &buffer->buffer))
		return nullptr;
	if (!dynamic && !UploadBuffer(store->resources, &buffer->buffer, 0, initial, size))
	{
		DestroyBuffer(store->resources, &buffer->buffer);
		return nullptr;
	}
	--store->freeCount;
	return buffer;
}

void *MapEngineBuffer(BufferStore *store, EngineBuffer *buffer, bool discard, uint32_t frame)
{
	if (buffer == nullptr || !buffer->dynamic || buffer->buffer.memory.mapped == nullptr)
		return nullptr;
	Lock lock(&store->lock);
	uint32_t region = buffer->region;
	if (discard)
	{
		// a fresh copy, as WRITE_DISCARD renames the buffer
		region = (buffer->region + 1) % buffer->regions;
		if (!CopyFree(buffer, region, frame))
		{
			++store->refusedDiscards;
			return nullptr;
		}
		buffer->region = region;
	}
	buffer->regionFrame[region] = frame;
	buffer->regionTaken[region] = true;
	return static_cast<unsigned char *>(buffer->buffer.memory.mapped) + EngineBufferOffset(buffer);
}

void ReleaseEngineBuffer(BufferStore *store, EngineBuffer *buffer, uint32_t frame)
{
	if (buffer == nullptr)
		return;
	Lock lock(&store->lock);
	if (store->releasedCount == BUFFER_RELEASE_QUEUE)
	{
		store->resources->device->vk.DeviceWaitIdle(store->resources->device->handle);
		for (uint32_t i = 0; i < store->releasedCount; ++i)
			GiveBack(store, store->released[i].buffer);
		store->releasedCount = 0;
	}
	store->released[store->releasedCount].buffer = buffer;
	store->released[store->releasedCount].frame = frame;
	++store->releasedCount;
}

void CollectReleasedBuffers(BufferStore *store, uint32_t finishedFrame)
{
	Lock lock(&store->lock);
	uint32_t kept = 0;
	for (uint32_t i = 0; i < store->releasedCount; ++i)
	{
		if (static_cast<int32_t>(finishedFrame - store->released[i].frame) >= 0)
			GiveBack(store, store->released[i].buffer);
		else
			store->released[kept++] = store->released[i];
	}
	store->releasedCount = kept;
}

uint32_t LiveBufferCount(const BufferStore *store)
{
	return BUFFER_POOL_SIZE - store->freeCount;
}

}  // namespace gfxvk
#endif  // T6_VULKAN
