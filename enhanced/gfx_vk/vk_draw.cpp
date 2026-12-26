// enhanced/gfx_vk/vk_draw.cpp: drawing with what a context has bound (vk_pass.h).
#ifdef T6_VULKAN
#include "enhanced/gfx_vk/vk_pass.h"

#include "../simd_draw.h"
#include <string.h>

namespace gfx {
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
	desc.vertexId = state->vertexShader->id | (models ? static_cast<uint64_t>(MODEL_VARIANT_ID) : 0);
	desc.pixelId = state->pixelShader != nullptr ? state->pixelShader->id : 0;
	desc.layoutId = state->vertexLayout->id;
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
		if (state->constants[i].data != nullptr && state->constants[i].epoch != state->context->epoch && !UploadConstants(state, i))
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
	if (bound.set == VK_NULL_HANDLE || ChangedSamplers(bound.samplers, state->samplers) != 0)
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

}  // namespace gfx
#endif  // T6_VULKAN
