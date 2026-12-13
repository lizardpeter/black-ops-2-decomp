// enhanced/gfx_vk/db_registry.cpp: database/db_registry.cpp's DB_UnbindRenderState for the Vulkan renderer.
#define T6_SOURCE "database/db_registry.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "qcommon/threads.h"
#include "enhanced/gfx_vk/vk_renderer.h"

void R_BeginRemoteScreenUpdate();  // MP 14071E160 (gfx_d3d/r_rendercmds.cpp)
void R_EndRemoteScreenUpdate();    // MP 14071E200
void R_SyncRenderThread();

// 140216470, Vulkan: as the faithful DB_UnbindRenderState (src/database/db_registry_store.cpp), with the render thread's
// pass letting go of its pixel shader, vertex shader and vertex layout where the Direct3D build unbinds them from the
// immediate context. They are binding state only (vk_pass.h), so they are cleared in the pass directly: this runs on
// the main thread while the render thread is idle, and going through the immediate context (RendererPass) would
// begin the render thread's frame from here.
void DB_UnbindRenderState()
{
	int remoteScreenUpdateNesting = 0;
	if (Sys_IsMainThread())
	{
		remoteScreenUpdateNesting = r_glob.remoteScreenUpdateNesting;
		while (r_glob.remoteScreenUpdateNesting)
			R_EndRemoteScreenUpdate();
	}
	R_SyncRenderThread();
	if (DX(device))
		R_ClearAllStreamSources(&gfxCmdBufState.prim);
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	gfxvk::PassState *bound = renderer != nullptr
		&& gfxCmdBufState.prim.device == reinterpret_cast<ID3D11DeviceContext *>(&renderer->immediate)
		? &renderer->immediatePass : nullptr;
	if (gfxCmdBufState.pixelShader && bound != nullptr)
		bound->pixelShader = nullptr;
	gfxCmdBufState.pixelShader = nullptr;
	if (gfxCmdBufState.vertexShader && bound != nullptr)
		bound->vertexShader = nullptr;
	gfxCmdBufState.vertexShader = nullptr;
	if (gfxCmdBufState.prim.vertexDecl)
	{
		if (bound != nullptr)
			gfxvk::SetVertexLayout(bound, nullptr);
		gfxCmdBufState.prim.vertexDecl = nullptr;
	}
	if (Sys_IsMainThread())
	{
		while (remoteScreenUpdateNesting--)
			R_BeginRemoteScreenUpdate();
	}
}
#endif
