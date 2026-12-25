// enhanced/include/enhanced/gfx_vk/vk_context.h: command contexts (docs/vulkan-renderer.md, "Constants", "Threads").
//
// The Direct3D build records on the immediate context (the render thread) and on deferred contexts (the worker
// threads, one each), and plays the workers' command lists back on the render thread in a fixed order. Here the
// immediate context records a primary command buffer and each deferred context a secondary one, which the render
// thread executes in the engine's order, inside the pass when the worker drew into one. Nothing is captured and
// replayed.
//
// Each context owns, per frame slot, a command pool and a ring of persistently mapped constant memory: a dirty constant
// buffer is copied into the ring and bound by offset (R_DrawIndexedPrimitive re-uploads a dirty one whole). A ring that
// fills during a frame moves on to another buffer, twice as large, kept for the slot's later frames. A slot is begun
// again only once its previous frame has left the GPU (BeginFrame waits for that).
//
// A context belongs to the one thread recording it. Freestanding: no C++ library.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_context.h"  // the Direct3D 12 renderer's
#endif
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_resources.h"

namespace gfx {

enum ContextKind : uint32_t
{
	CONTEXT_IMMEDIATE,  // primary command buffers: the render thread
	CONTEXT_DEFERRED,   // secondary command buffers: a worker, executed by the immediate context
};

enum : uint32_t { RING_MAX_BUFFERS = 8, CONTEXT_MAX_COLOR_TARGETS = 8 };

struct ConstantRing
{
	Buffer buffers[RING_MAX_BUFFERS];
	uint32_t count;      // buffers made so far for the slot
	uint32_t current;    // the one being filled
	VkDeviceSize used;   // bytes taken from it
};

// The attachments of the pass a deferred context draws into (the secondary command buffer inherits it).
struct PassFormats
{
	uint32_t colorCount;
	VkFormat colors[CONTEXT_MAX_COLOR_TARGETS];
	VkFormat depth;      // VK_FORMAT_UNDEFINED when none
	VkFormat stencil;    // the depth format again when it has stencil, else VK_FORMAT_UNDEFINED
	VkSampleCountFlagBits samples;
};

struct CommandContext
{
	Device *device;
	Resources *resources;
	ContextKind kind;
	VkDeviceSize ringSize;       // the first ring buffer's size
	VkDeviceSize alignment;      // minUniformBufferOffsetAlignment
	VkCommandPool pools[FRAME_SLOTS];
	VkCommandBuffer commands[FRAME_SLOTS];
	ConstantRing rings[FRAME_SLOTS];
	uint32_t slot;               // the slot being recorded
	uint32_t epoch;              // recordings begun: what was allocated from the ring in an earlier one may be gone
	bool recording;
};

// A context with its pools and first ring buffers (`ringSize` 0 picks 4 MiB).
bool CreateContext(CommandContext *context, Device *device, Resources *resources, ContextKind kind, VkDeviceSize ringSize);
// The GPU must be done with both slots.
void DestroyContext(CommandContext *context);

// Starts recording into `slot`'s command buffer, after resetting the slot's pool and ring. A deferred context that draws
// inside a pass names the pass's attachments in `pass`; one that records outside a pass (copies, clears of its own)
// passes null. The immediate context ignores `pass`. Null on failure.
VkCommandBuffer BeginContext(CommandContext *context, uint32_t slot, const PassFormats *pass);
bool EndContext(CommandContext *context);
// What an ended immediate context recorded, in the order to submit it.
inline const VkCommandBuffer *ContextCommands(const CommandContext *context, uint32_t *count)
{
	*count = 1;
	return &context->commands[context->slot];
}
// The command buffer being recorded.
inline VkCommandBuffer CurrentCommands(const CommandContext *context) { return context->commands[context->slot]; }

// `size` bytes of constant memory for this frame: where to write them, and the buffer and offset to bind.
struct Constants
{
	void *data;
	VkBuffer buffer;
	VkDeviceSize offset;
};
bool AllocateConstants(CommandContext *context, VkDeviceSize size, Constants *constants);

}  // namespace gfx
#endif  // T6_VULKAN
