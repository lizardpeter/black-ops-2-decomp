// enhanced/include/enhanced/gfx_dx12/dx_context.h: command contexts (vk_context.h's counterpart).
//
// Direct3D 12 has no lists that run inside another's (its bundles can't change targets), so a worker's list goes to the
// queue between two of the render thread's: executing it closes the render thread's list, and the frame is submitted
// as all of them in order, in one call. A context's list objects are used again as soon as they were submitted, its
// allocators only once their frame has finished.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_resources.h"

namespace gfx {

enum ContextKind : uint32_t { CONTEXT_IMMEDIATE, CONTEXT_DEFERRED };
enum : uint32_t { RING_MAX_BUFFERS = 8, CONTEXT_MAX_COLOR_TARGETS = 8, CONTEXT_MAX_LISTS = 512 };

struct ConstantRing
{
	Buffer buffers[RING_MAX_BUFFERS];
	uint32_t count;
	uint32_t current;
	DeviceSize used;
};

struct PassFormats
{
	uint32_t colorCount;
	DXGI_FORMAT colors[CONTEXT_MAX_COLOR_TARGETS];
	DXGI_FORMAT depth;
	uint32_t samples;
};

struct CommandContext
{
	Device *device;
	Resources *resources;
	ContextKind kind;
	DeviceSize ringSize;
	ID3D12CommandAllocator *allocators[FRAME_SLOTS];
	uint32_t listCount;                   // of them, made
	uint32_t listsUsed;                   // of them, recorded in this frame
	Commands current;                     // the one being recorded
	Commands order[FRAME_MAX_COMMAND_LISTS];  // the render thread's: this frame's lists and the workers', as they run
	uint32_t orderCount;
	ConstantRing rings[FRAME_SLOTS];
	uint32_t slot;
	uint32_t frame;                       // the frame number the slot was begun for
	uint32_t epoch;                       // frames begun: what an earlier one took from the ring may be gone
	uint32_t listEpoch;                   // lists begun: what an earlier one bound is not bound in this one
	bool recording;
	ID3D12GraphicsCommandList *lists[CONTEXT_MAX_LISTS];  // made as they are needed
};

bool CreateContext(CommandContext *context, Device *device, Resources *resources, ContextKind kind, DeviceSize ringSize);
void DestroyContext(CommandContext *context);
Commands BeginContext(CommandContext *context, uint32_t slot, const PassFormats *pass);
bool EndContext(CommandContext *context);
// Runs a finished worker's lists after what the render thread has recorded: its list is closed and another begun.
bool AppendContext(CommandContext *immediate, CommandContext *worker);

struct Constants
{
	void *data;
	const Buffer *buffer;
	DeviceSize offset;
};
bool AllocateConstants(CommandContext *context, DeviceSize size, Constants *constants);

inline const Commands *ContextCommands(const CommandContext *context, uint32_t *count)
{
	*count = context->orderCount;
	return context->order;
}
inline Commands CurrentCommands(const CommandContext *context) { return context->current; }

}  // namespace gfx
#endif  // T6_D3D12
