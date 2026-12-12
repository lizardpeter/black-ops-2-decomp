// enhanced/include/enhanced/gfx_vk/vk_buffer.h: the engine's vertex and index buffers (docs/vulkan-renderer.md, "Static
// geometry", "Dynamic geometry"; an engine ID3D11Buffer pointer holds an EngineBuffer from here).
//
// Static buffers (a zone's vertex and index data, Load_VertexBuffer / Load_IndexBuffer) are device-local and filled
// once through staging. Dynamic ones (D3D11_USAGE_DYNAMIC: the frame's 2D and effect geometry, the skinned vertices)
// are written by the CPU the way the engine maps them: a map with WRITE_DISCARD wants memory the GPU is not reading,
// which Direct3D gives by renaming the buffer; here a dynamic buffer has DYNAMIC_REGIONS copies in one persistently
// mapped VkBuffer, a discard moves on to the next copy, and a draw binds the buffer at the current copy's offset
// (EngineBufferOffset). WRITE_NO_OVERWRITE stays in the current copy. A copy is taken again only once the frames
// that used it have finished (frames before the one before the current, BeginFrame having waited for those); a frame
// that discards one buffer more often than that allows gets no memory (null) instead of memory the GPU may be reading,
// and the store counts it.
//
// Releases are deferred to the end of the frame they happen in, as for textures. Freestanding: no C++ library.
#pragma once
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_resources.h"

namespace gfxvk {

enum : uint32_t { BUFFER_POOL_SIZE = 65536, BUFFER_RELEASE_QUEUE = 8192, DYNAMIC_REGIONS = 8 };

enum EngineBufferUse : uint32_t
{
	ENGINE_VERTEX_BUFFER,
	ENGINE_INDEX_BUFFER,  // 16-bit indices
};

struct EngineBuffer
{
	Buffer buffer;
	uint32_t size;                          // what the engine asked for: one copy
	uint32_t regions;                       // 1 for a static buffer
	uint32_t region;                        // the copy being written and drawn from
	uint32_t regionFrame[DYNAMIC_REGIONS];  // the frame each copy was last taken in
	bool regionTaken[DYNAMIC_REGIONS];      // whether it has been taken at all (every frame number is a real frame)
	EngineBufferUse use;
	bool dynamic;
};

struct ReleasedBuffer
{
	EngineBuffer *buffer;
	uint32_t frame;
};

struct BufferStore
{
	Resources *resources;
	volatile int lock;
	EngineBuffer buffers[BUFFER_POOL_SIZE];
	uint32_t freeBuffers[BUFFER_POOL_SIZE];
	uint32_t freeCount;
	ReleasedBuffer released[BUFFER_RELEASE_QUEUE];
	uint32_t releasedCount;
	uint32_t refusedDiscards;               // maps refused for want of a free copy
};

void InitBufferStore(BufferStore *store, Resources *resources);
// The GPU must be idle: destroys every buffer still alive.
void DestroyBufferStore(BufferStore *store);

// A buffer of `size` bytes, static (filled from `initial`, which must then not be null) or dynamic (empty).
EngineBuffer *CreateEngineBuffer(BufferStore *store, uint32_t size, EngineBufferUse use, bool dynamic, const void *initial);

// Map: the start of the copy to write in `frame` (the engine adds its own offset). A discard moves to the next copy;
// null when that copy may still be in use, or for a static buffer.
void *MapEngineBuffer(BufferStore *store, EngineBuffer *buffer, bool discard, uint32_t frame);
// Where the current copy starts in the VkBuffer: the offset to bind it at.
inline VkDeviceSize EngineBufferOffset(const EngineBuffer *buffer)
{
	return static_cast<VkDeviceSize>(buffer->region) * buffer->size;
}

void ReleaseEngineBuffer(BufferStore *store, EngineBuffer *buffer, uint32_t frame);
void CollectReleasedBuffers(BufferStore *store, uint32_t finishedFrame);
uint32_t LiveBufferCount(const BufferStore *store);

}  // namespace gfxvk
#endif  // T6_VULKAN
