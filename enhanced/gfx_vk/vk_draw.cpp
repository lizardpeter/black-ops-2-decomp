// enhanced/gfx_vk/vk_draw.cpp: drawing with what a context has bound (vk_pass.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_pass.h"

#include <string.h>

namespace gfxvk {
namespace {

Image *Owner(Image *image)
{
	return image->owner != nullptr ? image->owner : image;
}

// The layout a bound texture is read in: a target's mips are moved to shader-read by PrepareDraw; any other image
// rests where its uploads left it.
VkImageLayout ReadLayout(Image *texture)
{
	Image *owner = Owner(texture);
	if (owner->desc.usage & (IMAGE_COLOR_TARGET | IMAGE_DEPTH_TARGET))
		return owner->info.depth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	// an image in the upload batch being recorded is back in its resting layout before the frame drawing it runs (the
	// renderer submits the batch ahead of the frame: RendererPresent)
	if (owner->pending)
		return (owner->desc.usage & IMAGE_SAMPLED) ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_GENERAL;
	return owner->layout;
}

}  // namespace

void SetShaders(PassState *state, const Shader *vertexShader, const Shader *pixelShader)
{
	state->vertexShader = vertexShader;
	state->pixelShader = pixelShader;
}

void SetVertexLayout(PassState *state, const VertexLayout *layout)
{
	state->vertexLayout = layout;
}

void SetStateBits(PassState *state, uint32_t stateBits0, uint32_t stateBits1)
{
	state->stateBits0 = stateBits0;
	state->stateBits1 = stateBits1;
}

void BindState(PassState *state, const StateObject *object, uint32_t stencilRef)
{
	if (object == nullptr)
		return;
	switch (object->kind)
	{
	case STATE_BLEND: state->blendState = object; break;
	case STATE_DEPTH_STENCIL: state->depthStencilState = object; state->stencilRef = stencilRef; break;
	case STATE_RASTER: state->rasterState = object; break;
	default: return;
	}
	const StateObject *blend = state->blendState, *depth = state->depthStencilState, *raster = state->rasterState;
	state->stateBits0 = (blend != nullptr ? blend->bits0 : 0u) | (raster != nullptr ? raster->bits0 : 0u);
	state->stateBits1 = (depth != nullptr ? depth->bits1 : 0u) | (raster != nullptr ? raster->bits1 : 0u);
	state->stencilWriteMask = depth != nullptr ? depth->stencilWriteMask : 0xFFu;
	state->depthBiasConstant = raster != nullptr ? raster->depthBias : 0.0f;
	state->depthBiasSlope = raster != nullptr ? raster->slopeScaledDepthBias : 0.0f;
}

void ResetStates(PassState *state)
{
	state->blendState = state->depthStencilState = state->rasterState = nullptr;
	state->stateBits0 = state->stateBits1 = 0;
	state->stencilRef = 0;
	state->stencilWriteMask = 0xFF;
	state->depthBiasConstant = state->depthBiasSlope = 0.0f;
}

void SetStencil(PassState *state, uint32_t reference, uint32_t writeMask)
{
	state->stencilRef = reference;
	state->stencilWriteMask = writeMask;
}

void SetDepthBias(PassState *state, float constant, float slope)
{
	state->depthBiasConstant = constant;
	state->depthBiasSlope = slope;
}

void SetScissor(PassState *state, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
	// D3D11_RECT; Vulkan's offset can't be negative, and an empty rectangle draws nothing either way
	if (left < 0)
		left = 0;
	if (top < 0)
		top = 0;
	state->scissor.offset.x = left;
	state->scissor.offset.y = top;
	state->scissor.extent.width = right > left ? static_cast<uint32_t>(right - left) : 0;
	state->scissor.extent.height = bottom > top ? static_cast<uint32_t>(bottom - top) : 0;
}

void SetSampler(PassState *state, uint32_t slot, uint8_t sampler)
{
	if (slot < PIPELINE_SAMPLERS && sampler < SAMPLER_MAX_UNIQUE)
		state->samplers[slot] = sampler;
}

void SetVertexStream(PassState *state, uint32_t stream, EngineBuffer *buffer, uint32_t offset, uint32_t stride)
{
	if (stream >= PIPELINE_MAX_VERTEX_BINDINGS)
		return;
	state->streams[stream].buffer = buffer;
	state->streams[stream].offset = offset;
	state->streams[stream].stride = stride;
}

void SetIndexBuffer(PassState *state, EngineBuffer *buffer, uint32_t offset)
{
	state->indexBuffer = buffer;
	state->indexOffset = offset;
}

namespace {

bool Upload(PassState *state, uint32_t slot)
{
	Constants constants;
	if (!AllocateConstants(state->context, state->constants[slot].size, &constants))
	{
		state->constants[slot].buffer = VK_NULL_HANDLE;
		return false;
	}
	memcpy(constants.data, state->constants[slot].data, state->constants[slot].size);
	state->constants[slot].buffer = constants.buffer;
	state->constants[slot].offset = constants.offset;
	state->constants[slot].epoch = state->context->epoch;
	return true;
}

}  // namespace

bool SetConstants(PassState *state, uint32_t slot, const void *data, uint32_t size)
{
	if (slot >= PIPELINE_CONSTANT_BUFFERS || state->context == nullptr)
		return false;
	state->constants[slot].data = data;
	state->constants[slot].size = size;
	return Upload(state, slot);
}

namespace {

// The pass opened and everything a draw reads bound: the pipeline, dynamic state, descriptors and vertex streams.
// The command buffer, or null (the draw is counted as skipped).
VkCommandBuffer BindDraw(PassState *state, PipelineTable *pipelines, VkPrimitiveTopology topology,
                         const Constants *models = nullptr, uint32_t modelCount = 1)
{
	PassFormats formats;
	const VkCommandBuffer commands = PrepareDraw(state, &formats);
	if (commands == VK_NULL_HANDLE)
	{
		++state->skippedDraws;
		return VK_NULL_HANDLE;
	}
	PipelineDesc desc;
	memset(&desc, 0, sizeof(desc));  // the table compares descriptions byte for byte
	desc.vertex = models ? state->vertexShader->modelModule : state->vertexShader->module;
	desc.pixel = state->pixelShader != nullptr ? state->pixelShader->module : VK_NULL_HANDLE;
	desc.vertexLayout = state->vertexLayout;
	desc.topology = topology;
	desc.stateBits0 = state->stateBits0;
	desc.stateBits1 = state->stateBits1;
	desc.pass = formats;
	DrawBindings &bound = state->bound;
	DrawStats &stats = state->stats;
	++stats.attempts;
	// A pool can recycle the same command buffer handle. Executing a secondary clears boundCommands too.
	const bool fresh = commands != state->boundCommands || bound.epoch != state->context->epoch || bound.table != pipelines;
	VkPipeline pipeline = state->boundPipeline;
	if (fresh || __builtin_memcmp(&bound.pipeline, &desc, sizeof(desc)) != 0)
	{
		++stats.pipelineLookups;
		pipeline = GetPipeline(pipelines, &desc);
	}
	if (pipeline == VK_NULL_HANDLE)
	{
		++state->skippedDraws;
		return VK_NULL_HANDLE;
	}
	const Device *device = state->context->device;
	const PipelineLayout *layout = pipelines->layout;
	if (fresh)
	{
		state->boundCommands = commands;
		bound = {};
		bound.table = pipelines;
		bound.epoch = state->context->epoch;
	}
	if (fresh || pipeline != state->boundPipeline)
	{
		device->vk.CmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
		state->boundPipeline = pipeline;
		__builtin_memcpy(&bound.pipeline, &desc, sizeof(desc));
	}

	// dynamic state: Direct3D's viewport (y down) flipped into Vulkan's, as everywhere in the renderer
	const VkViewport &d3d = state->viewport;
	const VkViewport viewport = {d3d.x, d3d.y + d3d.height, d3d.width, -d3d.height, d3d.minDepth, d3d.maxDepth};
	if (fresh || __builtin_memcmp(&bound.viewport, &viewport, sizeof(viewport)) != 0)
	{
		device->vk.CmdSetViewport(commands, 0, 1, &viewport);
		bound.viewport = viewport;
		++stats.dynamicWrites;
	}
	if (fresh || __builtin_memcmp(&bound.scissor, &state->scissor, sizeof(state->scissor)) != 0)
	{
		device->vk.CmdSetScissor(commands, 0, 1, &state->scissor);
		bound.scissor = state->scissor;
		++stats.dynamicWrites;
	}
	if (fresh || bound.bias != state->depthBiasConstant || bound.slope != state->depthBiasSlope)
	{
		device->vk.CmdSetDepthBias(commands, state->depthBiasConstant, 0.0f, state->depthBiasSlope);
		bound.bias = state->depthBiasConstant;
		bound.slope = state->depthBiasSlope;
		++stats.dynamicWrites;
	}
	if (fresh || bound.reference != state->stencilRef)
	{
		device->vk.CmdSetStencilReference(commands, VK_STENCIL_FACE_FRONT_AND_BACK, state->stencilRef);
		bound.reference = state->stencilRef;
		++stats.dynamicWrites;
	}
	if (fresh || bound.mask != state->stencilWriteMask)
	{
		device->vk.CmdSetStencilWriteMask(commands, VK_STENCIL_FACE_FRONT_AND_BACK, state->stencilWriteMask);
		bound.mask = state->stencilWriteMask;
		++stats.dynamicWrites;
	}

	// set 0 in one push: the constant buffers and the textures (an unbound one reads zeros: null descriptors)
	VkDescriptorBufferInfo buffers[PIPELINE_CONSTANT_BUFFERS];
	VkDescriptorImageInfo images[PIPELINE_TEXTURES];
	VkWriteDescriptorSet writes[3] = {};
	for (uint32_t i = 0; i < PIPELINE_CONSTANT_BUFFERS; ++i)
	{
		// Only this draw sees the batch. Keep the normal constant bindings free of temporary ring pointers.
		if (i == 3 && models)
		{
			buffers[i] = {models->buffer, models->offset, MODEL_BYTES * modelCount};
			continue;
		}
		// contents set in an earlier recording are uploaded again into this one's ring
		if (state->constants[i].data != nullptr && state->constants[i].epoch != state->context->epoch && !Upload(state, i))
		{
			++state->skippedDraws;
			return VK_NULL_HANDLE;
		}
		buffers[i].buffer = state->constants[i].buffer;
		buffers[i].offset = state->constants[i].buffer != VK_NULL_HANDLE ? state->constants[i].offset : 0;
		buffers[i].range = state->constants[i].buffer != VK_NULL_HANDLE ? state->constants[i].size : VK_WHOLE_SIZE;
	}
	for (uint32_t i = 0; i < PIPELINE_TEXTURES; ++i)
	{
		Image *const texture = state->textures[i];
		images[i].sampler = VK_NULL_HANDLE;
		images[i].imageView = texture != nullptr ? texture->view : VK_NULL_HANDLE;
		images[i].imageLayout = texture != nullptr ? ReadLayout(texture) : VK_IMAGE_LAYOUT_UNDEFINED;
	}
	writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	writes[0].dstBinding = 0;
	writes[0].descriptorCount = PIPELINE_CONSTANT_BUFFERS;
	writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
	writes[0].pBufferInfo = buffers;
	writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	writes[1].dstBinding = PIPELINE_TEXTURE_BINDING;
	writes[1].descriptorCount = PIPELINE_TEXTURES;
	writes[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
	writes[1].pImageInfo = images;
	const VkDescriptorBufferInfo camera = LatchBinding(layout->latch, state->context->slot, state->cameraMode);
	writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	writes[2].dstBinding = PIPELINE_CAMERA_BINDING;
	writes[2].descriptorCount = 1;
	writes[2].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
	writes[2].pBufferInfo = &camera;
	device->vk.CmdPushDescriptorSetKHR(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, layout->handle, 0, 3, writes);
	// Every pipeline in this table shares a layout. Pushing set 0 leaves compatible set 1 bound.
	if (bound.set == VK_NULL_HANDLE || __builtin_memcmp(bound.samplers, state->samplers, sizeof(bound.samplers)) != 0)
	{
		++stats.samplerLookups;
		const VkDescriptorSet set = SamplerSetByIndex(pipelines->layout, state->samplers);
		if (set == VK_NULL_HANDLE)
		{
			++state->skippedDraws;
			return VK_NULL_HANDLE;
		}
		BindSamplerSet(layout, commands, set);
		bound.set = set;
		__builtin_memcpy(bound.samplers, state->samplers, sizeof(bound.samplers));
	}

	// the vertex streams the declaration reads, each at its buffer's current copy
	for (uint32_t i = 0; i < state->vertexLayout->bindingCount; ++i)
	{
		const uint32_t binding = state->vertexLayout->bindings[i].binding;
		EngineBuffer *const buffer = binding < PIPELINE_MAX_VERTEX_BINDINGS ? state->streams[binding].buffer : nullptr;
		if (buffer == nullptr)
		{
			++state->skippedDraws;
			return VK_NULL_HANDLE;
		}
		const VkDeviceSize offset = EngineBufferOffset(buffer) + state->streams[binding].offset;
		const VkDeviceSize stride = state->streams[binding].stride;
		if (bound.vertices[binding] != buffer->buffer.handle || bound.offsets[binding] != offset || bound.strides[binding] != stride)
		{
			device->vk.CmdBindVertexBuffers2(commands, binding, 1, &buffer->buffer.handle, &offset, nullptr, &stride);
			bound.vertices[binding] = buffer->buffer.handle;
			bound.offsets[binding] = offset;
			bound.strides[binding] = stride;
			++stats.vertexBinds;
		}
	}
	return commands;
}

bool RecordIndexed(PassState *state, PipelineTable *pipelines, uint32_t indexCount, uint32_t firstIndex, int32_t baseVertex,
                   const Constants *models, uint32_t count)
{
	if (state->vertexShader == nullptr || state->vertexLayout == nullptr || state->indexBuffer == nullptr)
	{
		++state->skippedDraws;
		return false;
	}
	const VkCommandBuffer commands = BindDraw(state, pipelines, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, models, count);
	if (commands == VK_NULL_HANDLE)
		return false;
	const Device *device = state->context->device;
	const VkDeviceSize offset = EngineBufferOffset(state->indexBuffer) + state->indexOffset;
	if (state->bound.index != state->indexBuffer->buffer.handle || state->bound.indexOffset != offset)
	{
		device->vk.CmdBindIndexBuffer(commands, state->indexBuffer->buffer.handle, offset, VK_INDEX_TYPE_UINT16);
		state->bound.index = state->indexBuffer->buffer.handle;
		state->bound.indexOffset = offset;
		++state->stats.indexBinds;
	}
	device->vk.CmdDrawIndexed(commands, indexCount, count, firstIndex, baseVertex, 0);
	++state->draws;
	return true;
}

}  // namespace

void DrawIndexed(PassState *state, PipelineTable *pipelines, uint32_t indexCount, uint32_t firstIndex, int32_t baseVertex)
{
	RecordIndexed(state, pipelines, indexCount, firstIndex, baseVertex, nullptr, 1);
}

bool CanInstanceModels(const PassState *state, bool lit)
{
	if (!state || !state->vertexShader || !state->vertexShader->modelModule)
		return false;
	const uint32_t varying = lit ? 0xffu : 0x0fu;
	return !state->pixelShader || !(state->pixelShader->info.modelRowMask & varying);
}

bool DrawModelBatch(PassState *state, PipelineTable *pipelines, uint32_t indexCount, uint32_t firstIndex,
                    int32_t baseVertex, const Constants &records, uint32_t count, bool lit)
{
	if (count < 2 || count > MODEL_BATCH || !records.buffer || !CanInstanceModels(state, lit))
		return false;
	if (!RecordIndexed(state, pipelines, indexCount, firstIndex, baseVertex, &records, count))
		return false;
	++state->stats.modelBatches;
	state->stats.batchedModels += count;
	return true;
}

void Draw(PassState *state, PipelineTable *pipelines, VkPrimitiveTopology topology, uint32_t vertexCount, uint32_t firstVertex)
{
	if (state->vertexShader == nullptr || state->vertexLayout == nullptr)
	{
		++state->skippedDraws;
		return;
	}
	const VkCommandBuffer commands = BindDraw(state, pipelines, topology);
	if (commands == VK_NULL_HANDLE)
		return;
	state->context->device->vk.CmdDraw(commands, vertexCount, 1, firstVertex, 0);
	++state->draws;
}

void SaveBindings(const PassState *state, PassBindings *bindings)
{
	memset(bindings, 0, sizeof(*bindings));
	bindings->colorCount = state->colorCount;
	memcpy(bindings->colors, state->colors, sizeof(bindings->colors));
	bindings->depth = state->depth;
	bindings->viewport = state->viewport;
	bindings->scissor = state->scissor;
	memcpy(bindings->textures, state->textures, sizeof(bindings->textures));
	memcpy(bindings->samplers, state->samplers, sizeof(bindings->samplers));
	bindings->vertexShader = state->vertexShader;
	bindings->pixelShader = state->pixelShader;
	bindings->vertexLayout = state->vertexLayout;
	bindings->stateBits0 = state->stateBits0;
	bindings->stateBits1 = state->stateBits1;
	bindings->stencilRef = state->stencilRef;
	bindings->stencilWriteMask = state->stencilWriteMask;
	bindings->blendState = state->blendState;
	bindings->depthStencilState = state->depthStencilState;
	bindings->rasterState = state->rasterState;
	bindings->depthBiasConstant = state->depthBiasConstant;
	bindings->depthBiasSlope = state->depthBiasSlope;
	for (uint32_t i = 0; i < PIPELINE_MAX_VERTEX_BINDINGS; ++i)
	{
		bindings->streamBuffers[i] = state->streams[i].buffer;
		bindings->streamOffsets[i] = state->streams[i].offset;
		bindings->streamStrides[i] = state->streams[i].stride;
	}
	bindings->indexBuffer = state->indexBuffer;
	bindings->indexOffset = state->indexOffset;
}

void RestoreBindings(PassState *state, const PassBindings *bindings)
{
	SetTargets(state, bindings->colors, bindings->colorCount, bindings->depth);
	state->viewport = bindings->viewport;
	state->scissor = bindings->scissor;
	for (uint32_t i = 0; i < PASS_SHADER_RESOURCES; ++i)
		SetShaderResource(state, i, bindings->textures[i]);
	memcpy(state->samplers, bindings->samplers, sizeof(state->samplers));
	state->vertexShader = bindings->vertexShader;
	state->pixelShader = bindings->pixelShader;
	state->vertexLayout = bindings->vertexLayout;
	state->stateBits0 = bindings->stateBits0;
	state->stateBits1 = bindings->stateBits1;
	state->stencilRef = bindings->stencilRef;
	state->stencilWriteMask = bindings->stencilWriteMask;
	state->blendState = bindings->blendState;
	state->depthStencilState = bindings->depthStencilState;
	state->rasterState = bindings->rasterState;
	state->depthBiasConstant = bindings->depthBiasConstant;
	state->depthBiasSlope = bindings->depthBiasSlope;
	for (uint32_t i = 0; i < PIPELINE_MAX_VERTEX_BINDINGS; ++i)
	{
		state->streams[i].buffer = bindings->streamBuffers[i];
		state->streams[i].offset = bindings->streamOffsets[i];
		state->streams[i].stride = bindings->streamStrides[i];
	}
	state->indexBuffer = bindings->indexBuffer;
	state->indexOffset = bindings->indexOffset;
}

}  // namespace gfxvk
#endif  // T6_VULKAN
