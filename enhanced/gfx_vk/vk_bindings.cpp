// enhanced/gfx_vk/vk_bindings.cpp: what a context has bound, kept until something is drawn (vk_pass.h; the Direct3D 12
// renderer's too).
#ifdef T6_EXPLICIT
#include "enhanced/gfx_vk/vk_pass.h"

#include <string.h>

namespace gfx {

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

bool UploadConstants(PassState *state, uint32_t slot)
{
	Constants constants;
	if (!AllocateConstants(state->context, state->constants[slot].size, &constants))
	{
		state->constants[slot].buffer = nullptr;
		return false;
	}
	memcpy(constants.data, state->constants[slot].data, state->constants[slot].size);
	state->constants[slot].buffer = constants.buffer;
	state->constants[slot].offset = constants.offset;
	state->constants[slot].epoch = state->context->epoch;
	return true;
}

bool SetConstants(PassState *state, uint32_t slot, const void *data, uint32_t size)
{
	if (slot >= PIPELINE_CONSTANT_BUFFERS || state->context == nullptr)
		return false;
	state->constants[slot].data = data;
	state->constants[slot].size = size;
	return UploadConstants(state, slot);
}

bool CanInstanceModels(const PassState *state, bool lit)
{
#ifdef T6_D3D12
	(void)lit;
	return state != nullptr && state->vertexShader != nullptr;  // (dx_pass.cpp, DrawModelBatch)
#else
	if (!state || !state->vertexShader || !state->vertexShader->modelModule)
		return false;
	const uint32_t varying = lit ? 0xffu : 0x0fu;
	return !state->pixelShader || !(state->pixelShader->info.modelRowMask & varying);
#endif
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

}  // namespace gfx
#endif  // T6_EXPLICIT
