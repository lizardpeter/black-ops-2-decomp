// enhanced/gfx_vk/r_state_utils.cpp: gfx_d3d/r_state_utils.cpp's command buffer state set-up and shutdown for the
// Vulkan renderer. The faithful versions are in src/gfx_d3d/r_state_utils_store.cpp; the engine-side state is kept
// field for field.
#define T6_SOURCE "gfx_d3d/r_state_utils.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"

// 140764AC0 (MP; ZM 140762600, SP 14060A820), Vulkan: the faithful clears and pointers, then the context's default
// state: the whole scissor, no state objects (Direct3D's defaults; the engine binds a material's before any draw),
// sampler state 1 in every register.
void R_InitCmdBufState(GfxCmdBufState *state, const GfxBackEndData *backEndData)
{
	ID3D11DeviceContext *dev = state->prim.device;
	memset(state, 0, offsetof(GfxCmdBufState, prim));
	memset(&state->prim.indexBuffer, 0, offsetof(GfxCmdBufPrimState, constants[2]) - offsetof(GfxCmdBufPrimState, indexBuffer));
	memset(&state->prim.constantsDirty, 0, offsetof(GfxCmdBufState, depthRangeType) - offsetof(GfxCmdBufState, prim.constantsDirty));
	memset(state->vertexConstBuffer, 0, sizeof(state->vertexConstBuffer));
	memset(state->pixelConstBuffer, 0, sizeof(state->pixelConstBuffer));
	memset(state->alphaRef, 0, offsetof(GfxCmdBufState, renderTargetId) - offsetof(GfxCmdBufState, alphaRef));
	memset(&state->stateOverride, 0, 0xb);
	state->padTail = 0;
	state->prim.device = dev;
	state->vertexConstState[0] = reinterpret_cast<unsigned long long *>(state->vertexConstBuffer);
	state->pixelConstState[0] = reinterpret_cast<unsigned long long *>(state->pixelConstBuffer);
	state->prim.constants[0] = state->prim.constantsBuffer;
	state->vertexConstState[1] = reinterpret_cast<unsigned long long *>(state->vertexConstBuffer + 0x1320);
	state->pixelConstState[1] = reinterpret_cast<unsigned long long *>(state->pixelConstBuffer + 0x1320);
	state->prim.constants[1] = state->prim.constantsBuffer + 0x990;
	state->vertexConstState[2] = reinterpret_cast<unsigned long long *>(state->vertexConstBuffer + 0x1b40);
	state->pixelConstState[2] = reinterpret_cast<unsigned long long *>(state->pixelConstBuffer + 0x1b40);
	state->prim.constants[2] = state->prim.constantsBuffer + 0xda0;
	state->vertexConstState[3] = reinterpret_cast<unsigned long long *>(state->vertexConstBuffer + 0x1f40);
	state->pixelConstState[3] = reinterpret_cast<unsigned long long *>(state->pixelConstBuffer + 0x1f40);
	state->prim.constants[3] = state->prim.constantsBuffer + 0xfa0;
	state->backEndData = backEndData;
	state->depthRangeType = GFX_DEPTH_RANGE_FULL;
	state->depthRangeNear = 1.0f;
	state->depthRangeFar = 0.0f;
	state->renderTargetId = 0;
	if (gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, dev))
	{
		gfxvk::SetScissor(pass, 0, 0, 8192, 8192);
		gfxvk::ResetStates(pass);
	}
	for (unsigned i = 0; i < 16; ++i)
	{
		R_HW_ForceSamplerState(state->prim.device, i, 1u);
		state->refSamplerState[i] = 1;
		state->samplerState[i] = 1u;
	}
	state->prim.vertexDecl = reinterpret_cast<ID3D11InputLayout *>(0xffffffffull);
	state->pixelShader = reinterpret_cast<const MaterialPixelShader *>(0xffffffffull);
	state->stateOverride = 0;
}

// 140717650 (MP; ZM 140715200, SP 1405BE240), Vulkan: the index buffer, streams and textures unbound.
void R_ShutdownCmdBufState(GfxCmdBufState *state)
{
	gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, state->prim.device);
	if (state->prim.indexBuffer != nullptr)
	{
		state->prim.indexBuffer = nullptr;
		if (pass != nullptr)
			gfxvk::SetIndexBuffer(pass, nullptr, 0);
	}
	R_ClearAllStreamSources(&state->prim);
	for (unsigned i = 0; i < store_shaderImageSlotCount; ++i)
	{
		state->samplerTexture[i] = nullptr;
		if (pass != nullptr)
			gfxvk::SetShaderResource(pass, i, nullptr);
	}
	memset(state->prim.constants[3] + 0xb0, 0, 8);
	state->prim.constantsDirty[3] = true;
}
#endif
