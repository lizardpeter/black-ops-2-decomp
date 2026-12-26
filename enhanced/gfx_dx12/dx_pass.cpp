// enhanced/gfx_dx12/dx_pass.cpp: targets, states, clears, draws, copies and workers' lists (dx_pass.h).
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_pass.h"
#include "enhanced/gfx_vk/vk_renderer.h"
#include "enhanced/gfx_dx12/mips_dxbc.h"

#include "../simd_draw.h"
#include <string.h>

namespace gfx {
namespace {

enum : uint32_t { MAX_BARRIERS = 64 };

struct Barriers
{
	Commands commands;
	uint32_t count;
	D3D12_RESOURCE_BARRIER items[MAX_BARRIERS];
};

void Record(Barriers *barriers)
{
	if (barriers->count != 0)
		barriers->commands->ResourceBarrier(barriers->count, barriers->items);
	barriers->count = 0;
}

Image *Owner(Image *image)
{
	return image->owner != nullptr ? image->owner : image;
}

bool IsTarget(const Image *owner)
{
	return (owner->desc.usage & (IMAGE_COLOR_TARGET | IMAGE_DEPTH_TARGET)) != 0;
}

D3D12_RESOURCE_STATES AttachmentState(const Image *owner)
{
	return owner->info.depth ? D3D12_RESOURCE_STATE_DEPTH_WRITE : D3D12_RESOURCE_STATE_RENDER_TARGET;
}

void AddBarrier(Barriers *barriers, const Image *owner, uint32_t mip, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
{
	const uint32_t pieces = owner->layers * (owner->info.stencil ? 2 : 1);
	const bool whole = pieces == 1 && owner->desc.mips == 1;
	for (uint32_t i = 0; i < pieces; ++i)
	{
		if (barriers->count == MAX_BARRIERS)
			Record(barriers);
		D3D12_RESOURCE_BARRIER &barrier = barriers->items[barriers->count++];
		barrier = {};
		barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		barrier.Transition.pResource = owner->handle;
		barrier.Transition.Subresource = whole ? D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES : mip + i * owner->desc.mips;
		barrier.Transition.StateBefore = from;
		barrier.Transition.StateAfter = to;
	}
}

LocalLayout *FindLocal(PassState *state, const Image *owner, uint32_t mip)
{
	for (uint32_t i = 0; i < state->localCount; ++i)
		if (state->local[i].owner == owner && state->local[i].mip == mip)
			return &state->local[i];
	return nullptr;
}

// One mip of a target to `to`, unless it is there. A worker's first use of a mip records nothing: the render thread
// brings it there before the worker's lists run.
void Move(PassState *state, Barriers *barriers, Image *owner, uint32_t mip, D3D12_RESOURCE_STATES to)
{
	if (state->deferred)
	{
		LocalLayout *local = FindLocal(state, owner, mip);
		if (local != nullptr)
		{
			if (local->current != to)
				AddBarrier(barriers, owner, mip, local->current, to);
			local->current = to;
			return;
		}
		if (state->localCount < PASS_LOCAL_LAYOUTS)
		{
			state->local[state->localCount++] = {owner, mip, to, to};
			return;
		}
		++state->localOverflow;
	}
	D3D12_RESOURCE_STATES &from = owner->mipLayouts[mip];
	if (from != to)
		AddBarrier(barriers, owner, mip, from, to);
	from = to;
}

bool Recording(const PassState *state)
{
	return state->context != nullptr && state->context->recording && state->context->current != nullptr;
}

ViewHandle TargetDescriptor(const PassState *state, const TargetView *view)
{
	const Device *device = state->context->device;
	return view->kind == TARGET_BACK_BUFFER ? device->swapchain.views[device->imageIndex] : view->view;
}

void ToAttachment(PassState *state, Barriers *barriers, const TargetView *view)
{
	if (view != nullptr && view->image != nullptr)
		Move(state, barriers, view->image, view->mip, AttachmentState(view->image));
}

// What the list being recorded has, forgotten when it is a new one.
DrawBindings &Bound(PassState *state)
{
	if (state->bound.epoch != state->context->listEpoch || state->boundCommands != state->context->current)
	{
		state->bound = {};
		state->bound.epoch = state->context->listEpoch;
		state->boundCommands = state->context->current;
	}
	return state->bound;
}

// The list, for a copy.
Commands CopyCommands(PassState *state)
{
	return Recording(state) ? state->context->current : nullptr;
}

// A copy's subresources to `to`; or back, for a texture that isn't a target, to where shaders read it.
void CopyMove(PassState *state, Barriers *barriers, Image *owner, uint32_t mip, D3D12_RESOURCE_STATES to)
{
	if (IsTarget(owner))
		Move(state, barriers, owner, mip, to);
	else
		// (in the upload batch or not, a texture is at rest by the time the frame runs)
		AddBarrier(barriers, owner, mip, RestingState(owner), to);
}

void CopyDone(Barriers *barriers, Image *owner, uint32_t mip, D3D12_RESOURCE_STATES from)
{
	if (!IsTarget(owner))
		AddBarrier(barriers, owner, mip, from, RestingState(owner));
}

D3D12_TEXTURE_COPY_LOCATION Place(const Image *owner, uint32_t subresource)
{
	D3D12_TEXTURE_COPY_LOCATION place = {};
	place.pResource = owner->handle;
	place.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
	place.SubresourceIndex = subresource;
	return place;
}

D3D12_TEXTURE_COPY_LOCATION Place(const StagingTexture *staging, DXGI_FORMAT format)
{
	D3D12_TEXTURE_COPY_LOCATION place = {};
	place.pResource = staging->buffer.handle;
	place.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
	place.PlacedFootprint.Footprint = {format, staging->width, staging->height, staging->depth, staging->rowPitch};
	return place;
}

uint32_t MipSize(uint32_t size, uint32_t mip)
{
	return size >> mip != 0 ? size >> mip : 1;
}

}  // namespace

void InitPassState(PassState *state, CommandContext *context)
{
	const LatchLog log = state->latchLog;  // its memory is the pass's for good
	memset(state, 0, sizeof(*state));
	state->latchLog = log;
	state->context = context;
	state->deferred = context != nullptr && context->kind == CONTEXT_DEFERRED;
	state->scissor.extent = {8192, 8192};  // R_InitCmdBufState's: everything
	state->stencilWriteMask = 0xFF;
}

void EndPass(PassState *state)
{
	state->open = false;
}

void SetTargets(PassState *state, TargetView *const *colors, uint32_t colorCount, TargetView *depth)
{
	if (colorCount > CONTEXT_MAX_COLOR_TARGETS)
		colorCount = CONTEXT_MAX_COLOR_TARGETS;
	while (colorCount > 0 && colors[colorCount - 1] == nullptr)
		--colorCount;
	bool same = colorCount == state->colorCount && depth == state->depth;
	for (uint32_t i = 0; same && i < colorCount; ++i)
		same = colors[i] == state->colors[i];
	if (same)
		return;
	memset(state->colors, 0, sizeof(state->colors));
	for (uint32_t i = 0; i < colorCount; ++i)
		state->colors[i] = colors[i];
	state->colorCount = colorCount;
	state->depth = depth;
	state->bound.targets = false;
	state->open = false;
}

void SetViewport(PassState *state, float x, float y, float width, float height, float minDepth, float maxDepth)
{
	state->viewport = {x, y, width, height, minDepth, maxDepth};
}

void SetShaderResource(PassState *state, uint32_t slot, Image *image)
{
	if (slot < PASS_SHADER_RESOURCES)
		state->textures[slot] = image;
}

void ClearColor(PassState *state, TargetView *view, const float color[4])
{
	if (view == nullptr || view->kind == TARGET_DEPTH || !Recording(state))
		return;
	Barriers barriers;
	barriers.commands = state->context->current;
	barriers.count = 0;
	ToAttachment(state, &barriers, view);
	Record(&barriers);
	state->context->current->ClearRenderTargetView(CpuDescriptor(state->context->device, TargetDescriptor(state, view)), color, 0, nullptr);
}

void ClearDepthStencil(PassState *state, TargetView *view, uint32_t flags, float depth, uint8_t stencil)
{
	if (view == nullptr || view->kind != TARGET_DEPTH || !Recording(state))
		return;
	const uint32_t wanted = (flags & CLEAR_DEPTH ? D3D12_CLEAR_FLAG_DEPTH : 0) |
		(flags & CLEAR_STENCIL && view->aspect & ASPECT_STENCIL ? D3D12_CLEAR_FLAG_STENCIL : 0);
	if (wanted == 0)
		return;
	Barriers barriers;
	barriers.commands = state->context->current;
	barriers.count = 0;
	ToAttachment(state, &barriers, view);
	Record(&barriers);
	state->context->current->ClearDepthStencilView(CpuDescriptor(state->context->device, view->view), static_cast<D3D12_CLEAR_FLAGS>(wanted),
		depth, stencil, 0, nullptr);
}

Commands PrepareDraw(PassState *state, PassFormats *formats)
{
	if (!Recording(state))
		return nullptr;
	const Commands commands = state->context->current;
	Barriers barriers;
	barriers.commands = commands;
	barriers.count = 0;
	// the bound textures readable: a mip that is a target can't be (Direct3D 11 unbinds it)
	for (uint32_t slot = 0; slot < PASS_SHADER_RESOURCES; ++slot)
	{
		Image *const texture = state->textures[slot];
		if (texture == nullptr)
			continue;
		Image *const owner = Owner(texture);
		if (!IsTarget(owner))
			continue;
		const uint32_t first = texture->baseMip, last = texture->baseMip + texture->desc.mips;
		const auto conflicts = [&](const TargetView *view) { return view != nullptr && view->image == owner && view->mip >= first && view->mip < last; };
		bool conflict = conflicts(state->depth);
		for (uint32_t i = 0; i < state->colorCount && !conflict; ++i)
			conflict = conflicts(state->colors[i]);
		if (conflict)
		{
			++state->conflicts;
			state->textures[slot] = nullptr;
			continue;
		}
		for (uint32_t mip = first; mip < last && mip < IMAGE_MAX_MIPS; ++mip)
			Move(state, &barriers, owner, mip, RestingState(owner));
	}
	for (uint32_t i = 0; i < state->colorCount; ++i)
		ToAttachment(state, &barriers, state->colors[i]);
	ToAttachment(state, &barriers, state->depth);
	Record(&barriers);
	DrawBindings &bound = Bound(state);
	if (!bound.targets)
	{
		D3D12_CPU_DESCRIPTOR_HANDLE colors[CONTEXT_MAX_COLOR_TARGETS], depth;
		const Device *device = state->context->device;
		for (uint32_t i = 0; i < state->colorCount; ++i)
			colors[i] = state->colors[i] != nullptr ? CpuDescriptor(device, TargetDescriptor(state, state->colors[i])) : D3D12_CPU_DESCRIPTOR_HANDLE{0};
		if (state->depth != nullptr)
			depth = CpuDescriptor(device, state->depth->view);
		// an empty slot has no descriptor to give: the targets end before the first one (no material leaves a gap)
		uint32_t count = 0;
		while (count < state->colorCount && colors[count].ptr != 0)
			++count;
		commands->OMSetRenderTargets(count, colors, FALSE, state->depth != nullptr ? &depth : nullptr);
		bound.targets = true;
		++state->passes;
	}
	state->open = true;
	if (formats != nullptr)
	{
		memset(formats, 0, sizeof(*formats));
		formats->samples = 1;
		for (uint32_t i = 0; i < state->colorCount && state->colors[i] != nullptr; ++i)
		{
			formats->colors[i] = state->colors[i]->format;
			formats->samples = state->colors[i]->samples;
			formats->colorCount = i + 1;
		}
		if (state->depth != nullptr)
		{
			formats->depth = state->depth->format;
			formats->samples = state->depth->samples;
		}
	}
	return commands;
}

namespace {

// The constant buffer a stage of the next draw reads. The vertex shader of a draw whose camera may still turn has a copy
// of the ones with the camera's matrices, which the end of the frame writes (dx_latch.h).
bool LatchedConstants(PassState *state, CameraLatch *latch, uint32_t slot, D3D12_GPU_VIRTUAL_ADDRESS address, D3D12_GPU_VIRTUAL_ADDRESS *out)
{
	auto &constants = state->constants[slot];
	if (constants.latchedFrom != address || constants.latchedEpoch != state->context->epoch)
	{
		Constants copy;
		if (!AllocateConstants(state->context, constants.size, &copy))
			return false;
		memcpy(copy.data, constants.data, constants.size);
		if (!LogLatch(latch, &state->latchLog, slot, constants.data, constants.size, copy.data))
			return false;
		constants.latched = copy.buffer->address + copy.offset;
		constants.latchedFrom = address;
		constants.latchedEpoch = state->context->epoch;
	}
	*out = constants.latched;
	return true;
}

// `models`: the records of a batch, whose first the draw reads as cb3 (DrawModelBatch); null: what is bound.
Commands BindDraw(PassState *state, PipelineTable *pipelines, DrawTopology topology, const Constants *models = nullptr)
{
	PassFormats formats;
	const Commands commands = PrepareDraw(state, &formats);
	if (commands == nullptr)
		return nullptr;
	const PipelineLayout *layout = pipelines->layout;
	const Device *device = state->context->device;
	DrawBindings &bound = Bound(state);
	DrawStats &stats = state->stats;
	++stats.attempts;
	const bool fresh = bound.table != pipelines;
	const auto setConstants = [&](uint32_t parameter, D3D12_GPU_VIRTUAL_ADDRESS address) {
		if (bound.constants[parameter] == address)
			return;
		commands->SetGraphicsRootConstantBufferView(parameter, address);
		bound.constants[parameter] = address;
	};
	if (fresh)
	{
		commands->SetGraphicsRootSignature(layout->handle);
		bound.table = pipelines;
		bound.reference = 0;  // a list starts with it at 0
		// every parameter something to read, whether or not a shader declares it
		for (uint32_t i = 0; i < ROOT_TEXTURES; ++i)
			setConstants(i, layout->latch->zeros.address);
		for (uint32_t i = 0; i < PIPELINE_TEXTURES; ++i)
		{
			commands->SetGraphicsRootDescriptorTable(ROOT_TEXTURES + i, GpuDescriptor(device, layout->empty[0]));
			bound.textures[i] = layout->empty[0];
		}
		for (uint32_t i = 0; i < PIPELINE_SAMPLERS; ++i)
		{
			commands->SetGraphicsRootDescriptorTable(ROOT_SAMPLERS + i, GpuDescriptor(device, layout->samplers->unique[state->samplers[i]]));
			bound.samplers[i] = state->samplers[i];
		}
	}

	PipelineDesc desc;
	memset(&desc, 0, sizeof(desc));
	desc.vertexId = state->vertexShader->id;
	desc.pixelId = state->pixelShader != nullptr ? state->pixelShader->id : 0;
	desc.layoutId = state->vertexLayout->id;
	desc.topology = topology == D3D_PRIMITIVE_TOPOLOGY_LINELIST || topology == D3D_PRIMITIVE_TOPOLOGY_LINESTRIP ? D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE
		: topology == D3D_PRIMITIVE_TOPOLOGY_POINTLIST ? D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT : D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	desc.stateBits0 = state->stateBits0;
	desc.stateBits1 = state->stateBits1;
	desc.stencilWriteMask = state->stencilWriteMask;
	if (state->stateBits1 & 0x30)  // the polygon offset's bits
	{
		desc.depthBias = static_cast<int32_t>(state->depthBiasConstant);
		desc.depthBiasSlope = state->depthBiasSlope;
	}
	desc.pass = formats;
	if (bound.state == nullptr || memcmp(&bound.pipeline, &desc, sizeof(desc)) != 0)
	{
		++stats.pipelineLookups;
		ID3D12PipelineState *const pipeline = GetPipeline(pipelines, &desc, state->vertexShader->module,
			state->pixelShader != nullptr ? state->pixelShader->module : nullptr, state->vertexLayout);
		if (pipeline == nullptr)
			return nullptr;
		if (pipeline != bound.state)
			commands->SetPipelineState(pipeline);
		bound.state = pipeline;
		bound.pipeline = desc;
	}
	if (bound.topology != static_cast<uint32_t>(topology))
	{
		commands->IASetPrimitiveTopology(topology);
		bound.topology = topology;
	}
	if (fresh || memcmp(&bound.viewport, &state->viewport, sizeof(bound.viewport)) != 0)
	{
		const D3D12_VIEWPORT viewport = {state->viewport.x, state->viewport.y, state->viewport.width, state->viewport.height,
			state->viewport.minDepth, state->viewport.maxDepth};
		commands->RSSetViewports(1, &viewport);
		bound.viewport = state->viewport;
		++stats.dynamicWrites;
	}
	if (fresh || memcmp(&bound.scissor, &state->scissor, sizeof(bound.scissor)) != 0)
	{
		const D3D12_RECT scissor = {state->scissor.offset.x, state->scissor.offset.y,
			state->scissor.offset.x + static_cast<LONG>(state->scissor.extent.width), state->scissor.offset.y + static_cast<LONG>(state->scissor.extent.height)};
		commands->RSSetScissorRects(1, &scissor);
		bound.scissor = state->scissor;
		++stats.dynamicWrites;
	}
	if (bound.reference != state->stencilRef)
	{
		commands->OMSetStencilRef(state->stencilRef);
		bound.reference = state->stencilRef;
		++stats.dynamicWrites;
	}

	for (uint32_t i = 0; i < PIPELINE_CONSTANT_BUFFERS; ++i)
	{
		if (i == 3 && models != nullptr)
		{
			setConstants(ROOT_MODEL, models->buffer->address + models->offset);
			continue;
		}
		auto &constants = state->constants[i];
		if (constants.data == nullptr)
			continue;
		if (constants.epoch != state->context->epoch)
		{
			if (!UploadConstants(state, i))
				return nullptr;
		}
		if (constants.buffer == nullptr)
			continue;
		const D3D12_GPU_VIRTUAL_ADDRESS address = constants.buffer->address + constants.offset;
		if (i >= 2)
		{
			setConstants(ROOT_CONSTANTS + i - 2, address);
			continue;
		}
		D3D12_GPU_VIRTUAL_ADDRESS vertex = address;
		if (state->cameraMode != CAMERA_LATCH_OFF && !LatchedConstants(state, layout->latch, i, address, &vertex))
			return nullptr;
		setConstants(ROOT_VERTEX_CONSTANTS + i, vertex);
		setConstants(ROOT_PIXEL_CONSTANTS + i, address);
	}
	if (state->pixelShader != nullptr)
	{
		// only what the shader declares: anything else it can't read
		const ShaderInterface &info = state->pixelShader->info;
		for (uint32_t bits = info.textures & 0xFFFFu; bits != 0; bits &= bits - 1)
		{
			const uint32_t i = static_cast<uint32_t>(__builtin_ctz(bits));
			const Image *texture = state->textures[i];
			const ViewHandle view = texture != nullptr && texture->view != 0 ? texture->view : layout->empty[info.textureDim[i] < 7 ? info.textureDim[i] : 0];
			if (bound.textures[i] == view)
				continue;
			commands->SetGraphicsRootDescriptorTable(ROOT_TEXTURES + i, GpuDescriptor(device, view));
			bound.textures[i] = view;
		}
		for (unsigned changed = ChangedSamplers(bound.samplers, state->samplers); changed; changed &= changed - 1)
		{
			const unsigned i = __builtin_ctz(changed);
			commands->SetGraphicsRootDescriptorTable(ROOT_SAMPLERS + i, GpuDescriptor(device, layout->samplers->unique[state->samplers[i]]));
			bound.samplers[i] = state->samplers[i];
		}
	}

	for (uint32_t i = 0; i < state->vertexLayout->bindingCount; ++i)
	{
		const uint32_t binding = state->vertexLayout->bindings[i].binding;
		EngineBuffer *const buffer = binding < PIPELINE_MAX_VERTEX_BINDINGS ? state->streams[binding].buffer : nullptr;
		if (buffer == nullptr)
			return nullptr;
		const DeviceSize offset = EngineBufferOffset(buffer) + state->streams[binding].offset;
		const D3D12_VERTEX_BUFFER_VIEW view = {buffer->buffer.address + offset, static_cast<UINT>(buffer->buffer.size - offset), state->streams[binding].stride};
		if (memcmp(&bound.vertices[binding], &view, sizeof(view)) == 0)
			continue;
		commands->IASetVertexBuffers(binding, 1, &view);
		bound.vertices[binding] = view;
		++stats.vertexBinds;
	}
	return commands;
}

// The index buffer, for a list BindDraw has made ready
void BindIndices(PassState *state, Commands commands)
{
	const EngineBuffer *buffer = state->indexBuffer;
	const DeviceSize offset = EngineBufferOffset(buffer) + state->indexOffset;
	const D3D12_INDEX_BUFFER_VIEW view = {buffer->buffer.address + offset, static_cast<UINT>(buffer->buffer.size - offset), DXGI_FORMAT_R16_UINT};
	if (state->bound.index == view.BufferLocation)
		return;
	commands->IASetIndexBuffer(&view);
	state->bound.index = view.BufferLocation;
	++state->stats.indexBinds;
}

}  // namespace

void DrawIndexed(PassState *state, PipelineTable *pipelines, uint32_t indexCount, uint32_t firstIndex, int32_t baseVertex)
{
	const Commands commands = state->vertexShader != nullptr && state->vertexLayout != nullptr && state->indexBuffer != nullptr
		? BindDraw(state, pipelines, TOPOLOGY_TRIANGLE_LIST) : nullptr;
	if (commands == nullptr)
	{
		++state->skippedDraws;
		return;
	}
	BindIndices(state, commands);
	commands->DrawIndexedInstanced(indexCount, 1, firstIndex, baseVertex, 0);
	++state->draws;
}

// Everything is bound once, and then only cb3 moves from one model's record to the next: a root constant buffer is an
// address in the command list, so this needs neither the instanced shaders of the Vulkan renderer nor their limits (any
// shader does, and the pixel shader sees each model's own record).
bool DrawModelBatch(PassState *state, PipelineTable *pipelines, uint32_t indexCount, uint32_t firstIndex, int32_t baseVertex,
	const Constants &records, uint32_t count, bool lit)
{
	if (count < 2 || records.buffer == nullptr || !CanInstanceModels(state, lit) || state->vertexLayout == nullptr || state->indexBuffer == nullptr)
		return false;
	const Commands commands = BindDraw(state, pipelines, TOPOLOGY_TRIANGLE_LIST, &records);
	if (commands == nullptr)
		return false;
	BindIndices(state, commands);
	D3D12_GPU_VIRTUAL_ADDRESS address = state->bound.constants[ROOT_MODEL];
	commands->DrawIndexedInstanced(indexCount, 1, firstIndex, baseVertex, 0);
	for (uint32_t i = 1; i < count; ++i)
	{
		address += MODEL_RECORD;
		commands->SetGraphicsRootConstantBufferView(ROOT_MODEL, address);
		commands->DrawIndexedInstanced(indexCount, 1, firstIndex, baseVertex, 0);
	}
	state->bound.constants[ROOT_MODEL] = address;
	state->draws += count;
	++state->stats.modelBatches;
	state->stats.batchedModels += count;
	return true;
}

void Draw(PassState *state, PipelineTable *pipelines, DrawTopology topology, uint32_t vertexCount, uint32_t firstVertex)
{
	const Commands commands = state->vertexShader != nullptr && state->vertexLayout != nullptr ? BindDraw(state, pipelines, topology) : nullptr;
	if (commands == nullptr)
	{
		++state->skippedDraws;
		return;
	}
	commands->DrawInstanced(vertexCount, 1, firstVertex, 0);
	++state->draws;
}

void CopyStagingToImage(PassState *state, StagingTexture *source, Image *destination)
{
	const Commands commands = CopyCommands(state);
	if (commands == nullptr || source == nullptr || destination == nullptr)
		return;
	Image *const owner = Owner(destination);
	const uint32_t depth = owner->desc.type == IMAGE_3D ? owner->desc.depth : 1;
	if (owner->desc.width != source->width || owner->desc.height != source->height || depth != source->depth || owner->info.depth)
		return;
	Barriers barriers;
	barriers.commands = commands;
	barriers.count = 0;
	CopyMove(state, &barriers, owner, 0, D3D12_RESOURCE_STATE_COPY_DEST);
	Record(&barriers);
	const D3D12_TEXTURE_COPY_LOCATION to = Place(owner, 0), from = Place(source, owner->format);
	commands->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
	CopyDone(&barriers, owner, 0, D3D12_RESOURCE_STATE_COPY_DEST);
	Record(&barriers);
}

void RecordDynamicUploads(PassState *state, TextureStore *textures)
{
	if (state->deferred || !Recording(state))
		return;
	DynamicUpload uploads[DYNAMIC_TEXTURE_POOL_SIZE];
	const uint32_t count = TakeDynamicUploads(textures, uploads, DYNAMIC_TEXTURE_POOL_SIZE);
	for (uint32_t i = 0; i < count; ++i)
		CopyStagingToImage(state, uploads[i].source, uploads[i].image);
}

void CopyImageToStaging(PassState *state, StagingTexture *destination, Image *source)
{
	const Commands commands = CopyCommands(state);
	if (commands == nullptr || source == nullptr || destination == nullptr || !destination->readback)
		return;
	Image *const from = Owner(source);
	if (from->desc.width != destination->width || from->desc.height != destination->height || from->desc.samples != 1 || from->info.depth ||
	    from->info.bytesPerBlock * destination->width > destination->rowPitch)
		return;
	Barriers barriers;
	barriers.commands = commands;
	barriers.count = 0;
	CopyMove(state, &barriers, from, 0, D3D12_RESOURCE_STATE_COPY_SOURCE);
	Record(&barriers);
	const D3D12_TEXTURE_COPY_LOCATION to = Place(destination, from->format), at = Place(from, 0);
	commands->CopyTextureRegion(&to, 0, 0, 0, &at, nullptr);
	CopyDone(&barriers, from, 0, D3D12_RESOURCE_STATE_COPY_SOURCE);
	Record(&barriers);
}

void CopyImage(PassState *state, Image *destination, Image *source)
{
	const Commands commands = CopyCommands(state);
	if (commands == nullptr || source == nullptr || destination == nullptr)
		return;
	Image *const to = Owner(destination), *const from = Owner(source);
	if (to == from || to->desc.width != from->desc.width || to->desc.height != from->desc.height || to->desc.depth != from->desc.depth ||
	    to->desc.mips != from->desc.mips || to->desc.samples != from->desc.samples || to->layers != from->layers || to->aspect != from->aspect)
		return;
	Barriers barriers;
	barriers.commands = commands;
	barriers.count = 0;
	for (uint32_t mip = 0; mip < to->desc.mips; ++mip)
	{
		CopyMove(state, &barriers, from, mip, D3D12_RESOURCE_STATE_COPY_SOURCE);
		CopyMove(state, &barriers, to, mip, D3D12_RESOURCE_STATE_COPY_DEST);
	}
	Record(&barriers);
	commands->CopyResource(to->handle, from->handle);
	for (uint32_t mip = 0; mip < to->desc.mips; ++mip)
	{
		CopyDone(&barriers, from, mip, D3D12_RESOURCE_STATE_COPY_SOURCE);
		CopyDone(&barriers, to, mip, D3D12_RESOURCE_STATE_COPY_DEST);
	}
	Record(&barriers);
}

void CopyFirstMip(PassState *state, Image *destination, Image *source)
{
	const Commands commands = CopyCommands(state);
	if (commands == nullptr || source == nullptr || destination == nullptr)
		return;
	Image *const to = Owner(destination), *const from = Owner(source);
	if (to == from || to->desc.samples != from->desc.samples || to->aspect != from->aspect || to->layers != from->layers)
		return;
	Barriers barriers;
	barriers.commands = commands;
	barriers.count = 0;
	CopyMove(state, &barriers, from, 0, D3D12_RESOURCE_STATE_COPY_SOURCE);
	CopyMove(state, &barriers, to, 0, D3D12_RESOURCE_STATE_COPY_DEST);
	Record(&barriers);
	const D3D12_BOX box = {0, 0, 0, from->desc.width < to->desc.width ? from->desc.width : to->desc.width,
		from->desc.height < to->desc.height ? from->desc.height : to->desc.height, 1};
	const bool whole = box.right == from->desc.width && box.bottom == from->desc.height;  // depth and multisampled copies must be
	for (uint32_t i = 0; i < to->layers * (to->info.stencil ? 2 : 1); ++i)
	{
		const D3D12_TEXTURE_COPY_LOCATION at = Place(to, i * to->desc.mips), of = Place(from, i * from->desc.mips);
		commands->CopyTextureRegion(&at, 0, 0, 0, &of, whole ? nullptr : &box);
	}
	CopyDone(&barriers, from, 0, D3D12_RESOURCE_STATE_COPY_SOURCE);
	CopyDone(&barriers, to, 0, D3D12_RESOURCE_STATE_COPY_DEST);
	Record(&barriers);
}

void ResolveImage(PassState *state, Image *destination, Image *source)
{
	const Commands commands = CopyCommands(state);
	if (commands == nullptr || source == nullptr || destination == nullptr)
		return;
	Image *const to = Owner(destination), *const from = Owner(source);
	if (from->desc.samples <= 1 || to->desc.samples != 1 || to->desc.width != from->desc.width || to->desc.height != from->desc.height ||
	    from->info.depth || to->info.depth)
		return;
	Barriers barriers;
	barriers.commands = commands;
	barriers.count = 0;
	CopyMove(state, &barriers, from, 0, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
	CopyMove(state, &barriers, to, 0, D3D12_RESOURCE_STATE_RESOLVE_DEST);
	Record(&barriers);
	commands->ResolveSubresource(to->handle, 0, from->handle, 0, to->format);
	CopyDone(&barriers, from, 0, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
	CopyDone(&barriers, to, 0, D3D12_RESOURCE_STATE_RESOLVE_DEST);
	Record(&barriers);
}

void CopyBackBuffer(PassState *state, Image *destination)
{
	const Commands commands = CopyCommands(state);
	if (commands == nullptr || destination == nullptr || state->deferred)
		return;
	Image *const to = Owner(destination);
	const Device *device = state->context->device;
	const Swapchain &swapchain = device->swapchain;
	if (to->desc.width != swapchain.extent.width || to->desc.height != swapchain.extent.height || to->desc.samples != 1 ||
	    TypelessFormat(to->format) != TypelessFormat(swapchain.format))
		return;
	ID3D12Resource *const back = swapchain.images[device->imageIndex];
	D3D12_RESOURCE_BARRIER turn = {};
	turn.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	turn.Transition = {back, 0, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE};
	commands->ResourceBarrier(1, &turn);
	Barriers barriers;
	barriers.commands = commands;
	barriers.count = 0;
	CopyMove(state, &barriers, to, 0, D3D12_RESOURCE_STATE_COPY_DEST);
	Record(&barriers);
	D3D12_TEXTURE_COPY_LOCATION of = {};
	of.pResource = back;
	of.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
	const D3D12_TEXTURE_COPY_LOCATION at = Place(to, 0);
	commands->CopyTextureRegion(&at, 0, 0, 0, &of, nullptr);
	CopyDone(&barriers, to, 0, D3D12_RESOURCE_STATE_COPY_DEST);
	Record(&barriers);
	turn.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
	turn.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
	commands->ResourceBarrier(1, &turn);
}

namespace {

ID3D12PipelineState *MipPipeline(PipelineLayout *layout, DXGI_FORMAT format)
{
	for (auto &entry : layout->mips.pipelines)
	{
		if (entry.pipeline != nullptr && entry.format == format)
			return entry.pipeline;
		if (entry.pipeline != nullptr)
			continue;
		D3D12_GRAPHICS_PIPELINE_STATE_DESC info = {};
		info.pRootSignature = layout->handle;
		info.VS = {MIPS_VS, sizeof(MIPS_VS)};
		info.PS = {MIPS_PS, sizeof(MIPS_PS)};
		// nothing blended, no depth, no culling, every channel written
		DescribeState(0x18000000u, 2u, 0, &info.BlendState, &info.RasterizerState, &info.DepthStencilState);
		info.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
		info.SampleMask = UINT32_MAX;
		info.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		info.NumRenderTargets = 1;
		info.RTVFormats[0] = format;
		info.SampleDesc.Count = 1;
		if (FAILED(layout->device->handle->CreateGraphicsPipelineState(&info, __uuidof(ID3D12PipelineState), reinterpret_cast<void **>(&entry.pipeline))))
		{
			entry.pipeline = nullptr;
			return nullptr;
		}
		entry.format = format;
		return entry.pipeline;
	}
	return nullptr;
}

}  // namespace

void GenerateMips(PassState *state, Image *view)
{
	const Commands commands = CopyCommands(state);
	if (commands == nullptr || view == nullptr || state->deferred)
		return;
	Image *const owner = Owner(view);
	const uint32_t first = view->baseMip, last = first + view->desc.mips;
	if (owner->desc.samples != 1 || !(owner->desc.usage & IMAGE_COLOR_TARGET) || owner->desc.type != IMAGE_2D || last <= first + 1)
		return;
	Device *const device = state->context->device;
	PipelineLayout *const layout = &g_renderer->layout;
	MipMaker &mips = layout->mips;
	ID3D12PipelineState *const pipeline = MipPipeline(layout, view->format);
	if (pipeline == nullptr)
		return;
	commands->SetGraphicsRootSignature(layout->handle);
	commands->SetPipelineState(pipeline);
	commands->SetGraphicsRootDescriptorTable(ROOT_SAMPLERS, GpuDescriptor(device, mips.sampler));
	commands->IASetPrimitiveTopology(TOPOLOGY_TRIANGLE_LIST);
	Barriers barriers;
	barriers.commands = commands;
	barriers.count = 0;
	for (uint32_t mip = first + 1; mip < last && mip < IMAGE_MAX_MIPS; ++mip)
	{
		Move(state, &barriers, owner, mip - 1, STATE_READ);
		Move(state, &barriers, owner, mip, D3D12_RESOURCE_STATE_RENDER_TARGET);
		Record(&barriers);
		D3D12_SHADER_RESOURCE_VIEW_DESC from = {};
		from.Format = view->format;
		from.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		from.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		from.Texture2D.MostDetailedMip = mip - 1;
		from.Texture2D.MipLevels = 1;
		const ViewHandle source = mips.views[mips.next];
		mips.next = (mips.next + 1) % MIP_VIEWS;
		device->handle->CreateShaderResourceView(owner->handle, &from, CpuDescriptor(device, source));
		D3D12_RENDER_TARGET_VIEW_DESC to = {};
		to.Format = view->format;
		to.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
		to.Texture2D.MipSlice = mip;
		const D3D12_CPU_DESCRIPTOR_HANDLE target = CpuDescriptor(device, mips.target);  // read as it is recorded
		device->handle->CreateRenderTargetView(owner->handle, &to, target);
		commands->OMSetRenderTargets(1, &target, FALSE, nullptr);
		const uint32_t width = MipSize(owner->desc.width, mip), height = MipSize(owner->desc.height, mip);
		const D3D12_VIEWPORT viewport = {0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
		const D3D12_RECT scissor = {0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
		commands->RSSetViewports(1, &viewport);
		commands->RSSetScissorRects(1, &scissor);
		commands->SetGraphicsRootDescriptorTable(ROOT_TEXTURES, GpuDescriptor(device, source));
		commands->DrawInstanced(3, 1, 0, 0);
	}
	// the next draw sets everything again
	state->bound = {};
	state->boundCommands = nullptr;
}

bool FinishCommandList(PassState *worker)
{
	if (!Recording(worker) || !worker->deferred || !EndContext(worker->context))
		return false;
	// the bound state back to its defaults (the states stay for ExecuteCommandList)
	CommandContext *context = worker->context;
	const uint32_t localCount = worker->localCount, overflow = worker->localOverflow, passes = worker->passes;
	const DrawStats stats = worker->stats;
	LocalLayout local[PASS_LOCAL_LAYOUTS];
	memcpy(local, worker->local, sizeof(LocalLayout) * localCount);
	InitPassState(worker, context);
	memcpy(worker->local, local, sizeof(LocalLayout) * localCount);
	worker->localCount = localCount;
	worker->localOverflow = overflow;
	worker->passes = passes;
	worker->stats = stats;
	worker->finished = true;
	return true;
}

void ExecuteCommandList(PassState *immediate, PassState *worker)
{
	if (!Recording(immediate) || worker == nullptr || !worker->finished)
		return;
	Barriers barriers;
	barriers.commands = immediate->context->current;
	barriers.count = 0;
	for (uint32_t i = 0; i < worker->localCount; ++i)
	{
		const LocalLayout &local = worker->local[i];
		D3D12_RESOURCE_STATES &now = local.owner->mipLayouts[local.mip];
		if (now != local.first)
			AddBarrier(&barriers, local.owner, local.mip, now, local.first);
		now = local.current;  // where the worker's lists leave it
	}
	Record(&barriers);
	AppendContext(immediate->context, worker->context);
	immediate->stats.Add(worker->stats);
	worker->stats = {};
	worker->finished = false;
	worker->localCount = 0;
	worker->localOverflow = 0;
}

}  // namespace gfx
#endif  // T6_D3D12
