// enhanced/gfx_vk/r_state.cpp: gfx_d3d/r_state.cpp's target binding and clears for the Vulkan renderer. The context
// the engine passes (prim.device) is the renderer's command context; what it binds goes to its PassState (vk_pass.h),
// which opens passes as they are needed. The faithful versions are in src/gfx_d3d/r_state_store.cpp; the engine-side
// state each one keeps (renderTargetId, the viewport, the depth range, samplerTexture) is kept here line for line.
#define T6_SOURCE "gfx_d3d/r_state.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_image_release.h"
#include "gfx_d3d/r_state_store.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/engine_objects.h"
#include <math.h>
#include <stddef.h>

namespace {

gfxvk::PassState *PassOf(ID3D11DeviceContext *device)
{
	return gfxvk::RendererPass(gfxvk::g_renderer, device);
}

// PSSetShaderResources(slot, 1, views): `views` points at the view, as a GfxImage or GfxTexture does at its first field
gfxvk::Image *ViewAt(const void *views)
{
	if (views == nullptr)
		return nullptr;
	gfxvk::Image *image;
	memcpy(&image, views, sizeof(image));
	return image;
}

const gfxvk::StateObject *StateOf(const void *object)
{
	return static_cast<const gfxvk::StateObject *>(object);
}

}  // namespace

// 140766F00 (MP; ZM 140764A40, SP 14060CD20), Vulkan.
void R_SetRenderTarget(const StoreCmdBufContext *context, unsigned char id)
{
	GfxCmdBufState *s = context->state;
	if (s->renderTargetId == id)
		return;
	StoreRenderTarget &target = store_renderTargets[id];
	gfxvk::PassState *const pass = PassOf(s->prim.device);
	if (target.image)
	{
		// the target can't be read while it is drawn into: unbound from every texture slot that holds it
		const unsigned count = store_shaderImageSlotCount;
		for (unsigned i = 0; i < count; ++i)
		{
			if (s->samplerTexture[i] == target.image)
			{
				s->samplerTexture[i] = nullptr;
				if (pass != nullptr)
					gfxvk::SetShaderResource(pass, i, nullptr);
			}
		}
	}
	const StoreRenderTarget &previous = store_renderTargets[s->renderTargetId];
	const bool colorChanged = previous.colorView != target.colorView;
	if (colorChanged)
	{
		// the whole target, at the full depth range [0, 1] (reversed: near 1, far 0)
		s->viewport = {0, 0, static_cast<int>(target.width), static_cast<int>(target.height)};
		s->depthRangeType = GFX_DEPTH_RANGE_FULL;
		s->depthRangeNear = 1.0f;
		s->depthRangeFar = 0.0f;
	}
	if ((colorChanged || previous.depthView != target.depthView) && pass != nullptr)
	{
		gfxvk::TargetView *const color = gfxvk::TargetOf(target.colorView);
		gfxvk::SetTargets(pass, &color, 1, gfxvk::TargetOf(target.depthView));
		gfxvk::SetViewport(pass, static_cast<float>(s->viewport.x), static_cast<float>(s->viewport.y),
			static_cast<float>(s->viewport.width), static_cast<float>(s->viewport.height), s->depthRangeFar, s->depthRangeNear);
	}
	s->renderTargetId = id;
	context->source->viewMode = VIEW_MODE_NONE;
	context->source->viewportIsDirty = true;
}

// 1407670F0 (MP; ZM 140764C30, SP 14060CF10), Vulkan: the bound target's colour (mask 4) and depth and stencil
// (mask 1 and 2, D3D11_CLEAR_FLAG's bits), whole.
void Store_ClearScreen(GfxCmdBufState *state, unsigned char mask, const float *color, float depth, unsigned char stencil)
{
	const StoreRenderTarget &target = store_renderTargets[state->renderTargetId];
	gfxvk::PassState *const pass = PassOf(state->prim.device);
	if (pass == nullptr)
		return;
	if (target.colorView && (mask & 4))
		gfxvk::ClearColor(pass, gfxvk::TargetOf(target.colorView), color);
	if (mask & 3)
		gfxvk::ClearDepthStencil(pass, gfxvk::TargetOf(target.depthView), mask & 3, depth, stencil);
}
// 140766320 (MP; ZM 140763E60, SP 14060C080), Vulkan: the reflection probe's cube in texture 15 with its sampler,
// and its lighting into constant buffer 3.
void R_SetReflectionProbe(const StoreCmdBufContext *context, unsigned int reflectionProbeIndex)
{
	GfxCmdBufState *state = context->state;
	if ((state->pass->customSamplerFlags & 1u) == 0)
		return;
	GfxTexture *probeTex = &g_worldDraw->reflectionProbeTextures[reflectionProbeIndex];
	if (reinterpret_cast<GfxTexture *>(state->samplerTexture[15]) != probeTex)
	{
		state->samplerTexture[15] = reinterpret_cast<GfxImage *>(probeTex);
		if (gfxvk::PassState *pass = PassOf(state->prim.device))
			gfxvk::SetShaderResource(pass, 15, ViewAt(probeTex));
		if (state->samplerState[15] != 0x72u)
		{
			state->samplerState[15] = 0x72u;
			R_HW_ForceSamplerState(state->prim.device, 15u, 0x72u);
		}
		const GfxReflectionProbe &probe = g_worldDraw->reflectionProbes[reflectionProbeIndex];
		memcpy(state->prim.constants[3] + 0x80, &probe.lightingSH, sizeof(GfxLightingSH));
		state->prim.constantsDirty[3] = true;
	}
}

// 14072B110 (MP; ZM 140728CC0, SP 1405CC1E0), Vulkan.
void R_ChangeDepthRange(GfxCmdBufState *state, GfxDepthRangeType depthRangeType)
{
	if (state->depthRangeType == depthRangeType)
		return;
	state->depthRangeType = depthRangeType;
	if (depthRangeType == GFX_DEPTH_RANGE_SCENE)
	{
		state->depthRangeNear = 0.984375f;
		state->depthRangeFar = 0.0f;
	}
	else
	{
		state->depthRangeNear = 1.0f;
		state->depthRangeFar = 0.984375f;
	}
	if (gfxvk::PassState *pass = PassOf(state->prim.device))
		gfxvk::SetViewport(pass, static_cast<float>(state->viewport.x), static_cast<float>(state->viewport.y),
			static_cast<float>(state->viewport.width), static_cast<float>(state->viewport.height), state->depthRangeFar, state->depthRangeNear);
}

// 140766400 (MP; ZM 140763F40, SP 14060C160), Vulkan: every stream unbound.
void R_ClearAllStreamSources(GfxCmdBufPrimState *state)
{
	gfxvk::PassState *pass = PassOf(state->device);
	for (int i = 0; i < 3; ++i)
	{
		if (state->streams.vbs[i] != nullptr || state->streams.offsets[i] != 0 || state->streams.strides[i] != 0)
		{
			state->streams.vbs[i] = nullptr;
			state->streams.offsets[i] = 0;
			state->streams.strides[i] = 0;
			if (pass != nullptr)
				gfxvk::SetVertexStream(pass, static_cast<uint32_t>(i), nullptr, 0, 0);
		}
	}
}

// 1407664D0 (MP; ZM 140764010, SP 14060C230), Vulkan: the dirty constant buffers into the context's ring, then the
// draw.
void R_DrawIndexedPrimitive(const GfxCmdBufState *__restrict, GfxCmdBufPrimState *primState, const GfxDrawPrimArgs *args)
{
	gfxvk::PassState *pass = PassOf(primState->device);
	for (unsigned i = 0; i < 4; ++i)
	{
		if (!primState->constantsDirty[i])
			continue;
		if (pass != nullptr)
			gfxvk::SetConstants(pass, i, primState->constants[i], s_constantBufferSize[i]);
		primState->constantsDirty[i] = false;
	}
	if (pass == nullptr)
		return;
	R_VkSetDrawCamera(pass);
	gfxvk::DrawIndexed(pass, &gfxvk::g_renderer->pipelines, static_cast<uint32_t>(args->triCount * 3), static_cast<uint32_t>(args->baseIndex), 0);
}

// 1407665C0 (MP; ZM 140764100, SP 14060C320), Vulkan: the renderer's blend state object for the bits (vk_state.h,
// decoded through the same tables as the faithful D3D11_BLEND_DESC). The objects live with the renderer, one per
// distinct description, as Direct3D 11 hands back one object per distinct description.
ID3D11BlendState *R_HW_CreateBlendState(unsigned int stateBits0)
{
	return reinterpret_cast<ID3D11BlendState *>(const_cast<gfxvk::StateObject *>(gfxvk::BlendState(&gfxvk::g_renderer->states, stateBits0)));
}

// 1407666D0 (MP; ZM 140764210, SP 14060C430), Vulkan: the renderer's depth-stencil state object for the bits and
// stencil write mask.
ID3D11DepthStencilState *R_HW_CreateDepthStencilState(unsigned int stateBits1, unsigned char stencilMask)
{
	return reinterpret_cast<ID3D11DepthStencilState *>(const_cast<gfxvk::StateObject *>(gfxvk::DepthStencilState(&gfxvk::g_renderer->states, stateBits1, stencilMask)));
}

// 140766860 (MP; ZM 1407643A0, SP 14060C5C0), Vulkan: the state object for the bits and mask, bound unless the
// state's cached one is the same; as in the faithful function, the cache is compared and not updated (bugs.tsv B0037).
void R_HW_SetDepthStencilState(GfxCmdBufState *state, unsigned int stateBits1, unsigned char stencilRef, unsigned char stencilMask)
{
	const gfxvk::StateObject *object = StateOf(R_HW_CreateDepthStencilState(stateBits1, stencilMask));
	if (StateOf(state->depthStencilState) != object)
	{
		if (gfxvk::PassState *pass = PassOf(state->prim.device))
			gfxvk::BindState(pass, object, stencilRef);
	}
}

// 1407619E0, Vulkan: the white image and the default sampler in every register.
void R_ForceDefaultSamplers()
{
	gfxvk::PassState *pass = PassOf(gfxCmdBufState.prim.device);
	for (unsigned int i = 0; i < 16; ++i)
	{
		GfxImage *white = store_whiteImage;
		if (gfxCmdBufState.samplerTexture[i] != white)
		{
			gfxCmdBufState.samplerTexture[i] = white;
			if (pass != nullptr)
				gfxvk::SetShaderResource(pass, i, ViewAt(white));
		}
		if (gfxCmdBufState.refSamplerState[i] != 1)
		{
			gfxCmdBufState.refSamplerState[i] = 1;
			if (gfxCmdBufState.samplerState[i] != 1u)
			{
				R_HW_ForceSamplerState(gfxCmdBufState.prim.device, i, 1u);
				gfxCmdBufState.samplerState[i] = 1u;
			}
		}
	}
}
// 140766BC0 (MP; ZM 140764700, SP 14060C920), Vulkan.
void R_TextureOverride(const GfxBackEndData *__restrict data, const StoreCmdBufContext *context, unsigned int modelIndex, int textureOverride)
{
	if (textureOverride < 0)
		return;
	GfxCmdBufState *state = context->state;
	const unsigned short modelMask = static_cast<unsigned short>(1u << (modelIndex & 0x1fu));
	const Material *material = state->material;
	const GfxTextureOverride *overrides = data->textureOverrides;
	gfxvk::PassState *pass = PassOf(state->prim.device);
	while (textureOverride >= 0)
	{
		const GfxTextureOverride &ovr = overrides[textureOverride];
		if ((ovr.mat == nullptr || ovr.mat == material) && (ovr.dobjModelMask & modelMask) != 0)
		{
			if (ovr.type == 0)
			{
				for (unsigned i = 0; i < 16; ++i)
				{
					if (state->samplerTexture[i] == ovr.image.img1)
					{
						GfxImage *replacement = const_cast<GfxImage *>(ovr.image.img2);
						state->samplerTexture[i] = replacement;
						if (pass != nullptr)
							gfxvk::SetShaderResource(pass, i, ViewAt(replacement));
					}
				}
			}
			else if (ovr.type == 2)
			{
				R_UpdateCodeConstantFromVec4(context->source, ovr.shaderConst.constIdx, ovr.shaderConst.value);
			}
		}
		textureOverride = ovr.prev;
	}
}

// ---- the late latch's draws (P0165; docs/late-latch.md) ----------------------------------------------------------------

namespace {

// Kept in the unused end of the source state (R_InitCmdBufSourceState clears it): the CameraLatchMode of the view the
// source was last set up for.
static_assert(sizeof(GfxCmdBufSourceState::pad4) >= sizeof(unsigned), "the source state's unused end");
void SetSourceLatch(GfxCmdBufSourceState *source, unsigned mode)
{
	memcpy(source->pad4, &mode, sizeof(mode));
}
unsigned SourceLatch(const GfxCmdBufSourceState *source)
{
	unsigned mode;
	memcpy(&mode, source->pad4, sizeof(mode));
	return mode;
}

// Sprites placed at a world position on the CPU and drawn in clip space (RB_SetIdentity): turned with the view while
// this is set (render thread only).
bool s_latchIdentity;

}  // namespace

void R_VkLatchIdentity(bool on)
{
	s_latchIdentity = on;
}

void R_VkSetDrawCamera(gfxvk::PassState *pass)
{
	const GfxCmdBufSourceState *source = static_cast<const GfxCmdBufSourceState *>(pass->drawSource);
	if (source == nullptr)
	{
		if (pass->deferred)
		{
			pass->cameraMode = CAMERA_LATCH_OFF;
			return;
		}
		source = &gfxCmdBufSourceState;
	}
	const unsigned mode = SourceLatch(source);
	// what the view shows of the world; not the player's weapon, which moves with the camera, nor anything flat
	const bool turned = source->viewMode == VIEW_MODE_3D ? source->depthHackFlags == 0 : source->viewMode == VIEW_MODE_IDENTITY && s_latchIdentity && !pass->deferred;
	pass->cameraMode = turned ? mode : static_cast<unsigned>(CAMERA_LATCH_OFF);
}

void Store_Set3DView(GfxCmdBufSourceState *source);
const unsigned CONST_SRC_CODE_GAMETIME = 25;  // src/gfx_d3d/r_state_store.cpp

// 1407650C0 (MP; ZM 140762C00, SP 14060AE20), Vulkan: the faithful function, and whether the view is the scene's own,
// whose camera may turn until the GPU draws it. The marks CameraLatch_BeginScene left in the scene's view parms are also
// in the weapon's and the sonar's, which were copied from them, so it is the view info's own view parms that count.
void R_BeginView(GfxCmdBufSourceState *source, const GfxSceneDef *sceneDef, const GfxViewParms *viewParms)
{
	source->sceneDef = *sceneDef;
	source->viewParms3D = viewParms;
	source->skinnedPlacement.base.origin[0] = sceneDef->viewOffset[0];
	source->skinnedPlacement.base.origin[1] = sceneDef->viewOffset[1];
	source->skinnedPlacement.base.origin[2] = sceneDef->viewOffset[2];
	source->viewMode = VIEW_MODE_NONE;
	Store_Set3DView(source);
	source->materialTime = 0.0f;
	source->destructibleBurnAmount = 0.0f;
	const float t = source->sceneDef.floatTime;
	const float frac = t - floorf(t);
	const float angle = frac * 6.2831854820251465f;
	source->input.consts[CONST_SRC_CODE_GAMETIME][0] = sinf(angle);
	source->input.consts[CONST_SRC_CODE_GAMETIME][1] = cosf(angle);
	source->input.consts[CONST_SRC_CODE_GAMETIME][2] = frac;
	source->input.consts[CONST_SRC_CODE_GAMETIME][3] = t;
	++source->constVersions[CONST_SRC_CODE_GAMETIME];
	const bool scene = reinterpret_cast<const char *>(sceneDef) - reinterpret_cast<const char *>(viewParms) ==
		static_cast<ptrdiff_t>(offsetof(GfxViewInfo, sceneDef) - offsetof(GfxViewInfo, viewParms));
	SetSourceLatch(source, scene ? CameraLatch_Marked(viewParms) : static_cast<unsigned>(CAMERA_LATCH_OFF));
}

extern GfxImage *store_shadowmapSun;
extern GfxImage *store_shadowmapSpot;
void R_DrawEmissiveFXCallback(const void *userData, const StoreCmdBufContext *context, const GfxViewInfo *viewInfo);

// 1407671A0 (MP; ZM 140764CE0, SP 14060CFC0), Vulkan: the faithful function, with the source its draws are made from
// known to the pass (R_VkSetDrawCamera). The weapon's effects (draw list 14: its muzzle flash) stay with the weapon.
void R_DrawCall(StoreDrawCallCallback callback, const void *userData, GfxCmdBufSourceState *source, const GfxViewInfo *viewInfo, const GfxViewParms *viewParms, const GfxCmdBuf *cmdBuf)
{
	R_BeginView(source, &viewInfo->sceneDef, viewParms);
	if (callback == R_DrawEmissiveFXCallback && static_cast<const int *>(userData)[1] == 0x14)
		SetSourceLatch(source, CAMERA_LATCH_OFF);
	GfxCmdBufState state;
	state.prim.device = cmdBuf->device;
	gfxvk::PassState *const pass = PassOf(cmdBuf->device);
	if (pass != nullptr)
		pass->drawSource = source;
	R_InitCmdBufState(&state, source->input.data);
	source->input.codeImages[33] = store_shadowmapSun;
	if (store_shadowmapSpot)
		source->input.codeImages[34] = store_shadowmapSpot;
	const StoreCmdBufContext context{source, &state};
	callback(userData, &context, viewInfo);
	R_ShutdownCmdBufState(&state);
	if (pass != nullptr)
		pass->drawSource = nullptr;
}
#endif
