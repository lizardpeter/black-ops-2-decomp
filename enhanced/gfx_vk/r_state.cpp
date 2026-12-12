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

namespace {

gfxvk::PassState *PassOf(ID3D11DeviceContext *device)
{
	return gfxvk::RendererPass(gfxvk::g_renderer, device);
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
#endif
