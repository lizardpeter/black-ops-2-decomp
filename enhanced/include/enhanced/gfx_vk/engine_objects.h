// enhanced/include/enhanced/gfx_vk/engine_objects.h: where the Vulkan renderer's objects live in the engine's own
// structures. A GfxImage's texture field holds the renderer's Image where the Direct3D build keeps a shader resource
// view (vk_texture.h); StoreRenderTarget's colorView and depthView hold TargetViews where it keeps render target and
// depth-stencil views (vk_target.h). For the engine-side files of enhanced/gfx_vk/ only.
#pragma once
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "enhanced/gfx_vk/vk_renderer.h"
#include <string.h>

namespace gfxvk {

inline Image *TextureOf(const GfxImage *image)
{
	Image *texture;
	memcpy(&texture, &image->texture, sizeof(texture));
	return texture;
}

inline void SetTexture(GfxImage *image, Image *texture)
{
	memcpy(&image->texture, &texture, sizeof(texture));
}

inline TargetView *TargetOf(void *view)
{
	return static_cast<TargetView *>(view);
}

// The frame a release happens in: what it releases goes once that frame has finished.
inline uint32_t ReleaseFrame()
{
	return g_renderer->device.frameNumber;
}

}  // namespace gfxvk

#ifdef T6_GFX_ENGINE_HELPERS
// r_store_local.h's inline helpers that call Direct3D, for the Vulkan renderer (for files that include r_store_local.h;
// define T6_GFX_ENGINE_HELPERS before this header).

// Store_FlushViewportToHardware: the source's viewport into the state and, when it changed, the context's.
inline void Vk_FlushViewportToHardware(GfxCmdBufSourceState *source, GfxCmdBufState *state)
{
	GfxViewport viewport;
	R_GetViewport(source, &viewport);
	if (viewport.x != state->viewport.x || viewport.y != state->viewport.y || viewport.width != state->viewport.width
		|| viewport.height != state->viewport.height)
	{
		state->viewport = viewport;
		if (gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, state->prim.device))
			gfxvk::SetViewport(pass, static_cast<float>(viewport.x), static_cast<float>(viewport.y), static_cast<float>(viewport.width),
				static_cast<float>(viewport.height), state->depthRangeFar, state->depthRangeNear);
	}
	R_UpdateViewport(source, &viewport);
}

// Store_FinishDeferredCmdBuf: a worker's FinishCommandList, its list (the worker's pass state, vk_pass.h) in
// dx.cmdBuf's list slot. A worker that recorded nothing still gives an (empty) list, as Direct3D does.
inline void Vk_FinishDeferredCmdBuf(GfxCmdBuf *cmdBuf)
{
	ID3D11DeviceContext *context = DX(cmdBuf)[cmdBuf->viewIndex].context[cmdBuf->deviceIndex];
	gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, context);
	void **listSlot = &DX(cmdBuf)[cmdBuf->viewIndex].list[cmdBuf->deviceIndex];
	*listSlot = pass != nullptr && gfxvk::FinishCommandList(pass) ? pass : nullptr;
}

// Store_ExecuteAndReleaseDeferredCmdList: the list executed on the render thread's context, and the slot emptied
// (the list's "release": the worker records again in the next frame).
inline void Vk_ExecuteAndReleaseDeferredCmdList(void **commandListSlot)
{
	gfxvk::PassState *worker = static_cast<gfxvk::PassState *>(*commandListSlot);
	if (worker != nullptr)
	{
		if (gfxvk::PassState *immediate = gfxvk::RendererPass(gfxvk::g_renderer, &gfxvk::g_renderer->immediate))
			gfxvk::ExecuteCommandList(immediate, worker);
	}
	*commandListSlot = nullptr;
}

// ID3D11DeviceContext::End on an event query (the frame's fences): it marks the frame being recorded.
inline void Vk_EndEventQuery(ID3D11Query *query)
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	gfxvk::CommandContext *context = gfxvk::RendererFrameContext(renderer);
	if (context != nullptr)
		gfxvk::EndQuery(&renderer->queries, reinterpret_cast<gfxvk::Query *>(query), context->commands[context->slot], renderer->device.frameNumber);
}
#endif
#endif
