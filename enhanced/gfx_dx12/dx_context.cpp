// enhanced/gfx_dx12/dx_context.cpp: command contexts and their constant rings (dx_context.h).
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_context.h"

#include <string.h>

namespace gfx {
namespace {

bool AddRingBuffer(CommandContext *context, ConstantRing *ring, DeviceSize size)
{
	if (ring->count == RING_MAX_BUFFERS)
		return false;
	BufferDesc desc = {};
	desc.size = size;
	desc.kind = BUFFER_DYNAMIC;
	if (!CreateBuffer(context->resources, &desc, &ring->buffers[ring->count]))
		return false;
	++ring->count;
	return true;
}

// The next list, recording.
bool OpenList(CommandContext *context)
{
	context->current = nullptr;
	if (context->listsUsed == CONTEXT_MAX_LISTS)
		return false;
	ID3D12CommandAllocator *const allocator = context->allocators[context->slot];
	if (context->listsUsed == context->listCount)
	{
		if (FAILED(context->device->handle->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator, nullptr, __uuidof(ID3D12GraphicsCommandList),
		        reinterpret_cast<void **>(&context->lists[context->listCount]))))
			return false;
		++context->listCount;
	}
	else if (FAILED(context->lists[context->listsUsed]->Reset(allocator, nullptr)))
		return false;
	context->current = context->lists[context->listsUsed++];
	++context->listEpoch;
	ID3D12DescriptorHeap *const heaps[2] = {context->device->descriptors[DESCRIPTOR_TEXTURE].heap, context->device->descriptors[DESCRIPTOR_SAMPLER].heap};
	context->current->SetDescriptorHeaps(2, heaps);
	return true;
}

bool CloseList(CommandContext *context)
{
	if (context->current == nullptr || context->orderCount == FRAME_MAX_COMMAND_LISTS)
		return false;
	const bool closed = SUCCEEDED(context->current->Close());
	if (closed)
		context->order[context->orderCount++] = context->current;
	else if (context->device->host.message != nullptr)
		context->device->host.message("Direct3D 12: a command list could not be closed");
	context->current = nullptr;
	return closed;
}

}  // namespace

bool CreateContext(CommandContext *context, Device *device, Resources *resources, ContextKind kind, DeviceSize ringSize)
{
	memset(context, 0, sizeof(*context));
	context->device = device;
	context->resources = resources;
	context->kind = kind;
	context->ringSize = ringSize != 0 ? ringSize : 4ull << 20;
	context->frame = UINT32_MAX;
	for (uint32_t slot = 0; slot < FRAME_SLOTS; ++slot)
	{
		if (FAILED(device->handle->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator),
		        reinterpret_cast<void **>(&context->allocators[slot]))) ||
		    !AddRingBuffer(context, &context->rings[slot], context->ringSize))
		{
			DestroyContext(context);
			return false;
		}
	}
	return true;
}

void DestroyContext(CommandContext *context)
{
	if (context->device == nullptr)
		return;
	for (uint32_t i = 0; i < context->listCount; ++i)
		Release(context->lists[i]);
	for (uint32_t slot = 0; slot < FRAME_SLOTS; ++slot)
	{
		ConstantRing *ring = &context->rings[slot];
		for (uint32_t i = 0; i < ring->count; ++i)
			DestroyBuffer(context->resources, &ring->buffers[i]);
		Release(context->allocators[slot]);
	}
	memset(context, 0, sizeof(*context));
}

Commands BeginContext(CommandContext *context, uint32_t slot, const PassFormats *)
{
	// a worker's may be begun more than once in a frame: what it recorded before has yet to run
	if (context->frame != context->device->frameNumber)
	{
		context->frame = context->device->frameNumber;
		context->slot = slot;
		context->listsUsed = 0;
		context->rings[slot].current = 0;
		context->rings[slot].used = 0;
		++context->epoch;
		if (FAILED(context->allocators[slot]->Reset()))
			return nullptr;
	}
	context->orderCount = 0;
	if (!OpenList(context))
		return nullptr;
	context->recording = true;
	return context->current;
}

bool EndContext(CommandContext *context)
{
	if (!context->recording)
		return false;
	context->recording = false;
	return CloseList(context);
}

bool AppendContext(CommandContext *immediate, CommandContext *worker)
{
	if (!CloseList(immediate))
		return false;
	for (uint32_t i = 0; i < worker->orderCount && immediate->orderCount < FRAME_MAX_COMMAND_LISTS; ++i)
		immediate->order[immediate->orderCount++] = worker->order[i];
	return OpenList(immediate);
}

bool AllocateConstants(CommandContext *context, DeviceSize size, Constants *constants)
{
	ConstantRing *ring = &context->rings[context->slot];
	const DeviceSize ALIGNMENT = D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;
	for (;;)
	{
		const Buffer *buffer = &ring->buffers[ring->current];
		const DeviceSize offset = (ring->used + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
		if (offset + size <= buffer->size)
		{
			ring->used = offset + size;
			constants->data = static_cast<unsigned char *>(buffer->memory.mapped) + offset;
			constants->buffer = buffer;
			constants->offset = offset;
			return true;
		}
		// full: on to the next buffer, made twice as large the first time
		if (ring->current + 1 == ring->count && !AddRingBuffer(context, ring, buffer->size * 2 > size ? buffer->size * 2 : size))
			return false;
		++ring->current;
		ring->used = 0;
	}
}

}  // namespace gfx
#endif  // T6_D3D12
