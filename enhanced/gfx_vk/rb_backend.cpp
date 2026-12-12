// enhanced/gfx_vk/rb_backend.cpp: gfx_d3d/rb_backend.cpp's presentation and the render thread's uploads for the
// Vulkan renderer. RB_RenderThread itself is the enhanced build's (enhanced/gfx_d3d/rb_backend.cpp: P0008, P0009),
// with the three renderer-specific pieces it calls defined here: the frame's uploads, the swapchain's resize and
// whether there is a swapchain. The faithful versions are in src/gfx_d3d/rb_backend.cpp.
#define T6_SOURCE "gfx_d3d/rb_backend.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include <d3d11.h>
#include "gfx_d3d/r_pipeline_state_store.h"  // GfxBackEndData
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_rendercmds.h"
#include "qcommon/threads.h"
#include "ui/ui.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "universal/win_common.h"
#include "win32/win_local.h"
#include "enhanced/gfx_vk/engine_objects.h"
#include "enhanced/gfx_vk/vk_win32.h"
#include <string.h>

extern const dvar_t *r_vsync;
extern const dvar_t *r_loadingScreen;
extern const dvar_t *r_texFilterQuality;
extern const dvar_t *r_warmShaders;
extern const dvar_t *r_fullscreen;
extern int g_showCursor;
extern int g_showGameCursor;
extern void *s_renderThreadBackEndData;
void R_DX11_ReleaseSamplerStates();
void Material_WarmAllShaders();
void WebM_Capture_Frame();
void store_1407362F0();
void WebM_FrameAllAutoFrames();
extern bool store_1421E2467;
extern bool store_14421181E;
extern HANDLE store_143063C80;
void R_ShutdownRenderTargets();
void R_InitRenderTargets();
void RB_InitCodeImages();
void R_SetWndParms(GfxWindowParms *wndParms);
void R_StoreWindowSettings(const GfxWindowParms *wndParms);

namespace {

// Map with WRITE_DISCARD: the buffer's next copy, in the frame being recorded (vk_buffer.h).
void *MapDiscard(ID3D11Buffer *buffer)
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	return gfxvk::MapEngineBuffer(&renderer->buffers, reinterpret_cast<gfxvk::EngineBuffer *>(buffer), true, renderer->device.frameNumber);
}

}  // namespace

// 140736BA0 (Store only; ZM 140734750, SP 1405D7680), Vulkan: a dynamic mesh's indices and vertices into the next copy
// of its buffers. A copy that is still in use (more discards in a frame than the buffer has copies) is not written,
// and the store counts it.
void RB_UploadDynamicBuffers(GfxMeshData *mesh)
{
	if (mesh->ib && mesh->indexCount)
	{
		unsigned count = mesh->indexCount;
		if (count >= mesh->totalIndexCount)
			count = mesh->totalIndexCount;
		if (void *mapped = MapDiscard(mesh->ib))
			memcpy(mapped, mesh->indices, static_cast<int>(count + count));
	}
	GfxVertexBufferState *vb = &mesh->vb;
	if (vb->buffer && vb->used)
	{
		int bytes = vb->total;
		if (vb->used < bytes)
			bytes = vb->used;
		if (void *mapped = MapDiscard(vb->buffer))
			memcpy(mapped, vb->verts, bytes);
	}
}

// The render thread's uploads before its frame (the skinned vertex cache and the three dynamic meshes), then the
// frame; as enhanced/gfx_d3d/rb_backend.cpp's, through the Vulkan maps.
void RB_RenderThreadFrame();
void R_VkApplyFullscreenRequest();
void RB_RenderThreadDrawFrame()
{
	// a fullscreen change asked for on another thread (the window procedure), made between frames
	R_VkApplyFullscreenRequest();
	Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
	GfxBackEndData *data = static_cast<GfxBackEndData *>(s_renderThreadBackEndData);
	GfxVertexBufferState *skinnedCacheVb = data->skinnedCacheVb;
	if (skinnedCacheVb->buffer)
	{
		int bytes = skinnedCacheVb->total;
		if (skinnedCacheVb->used < bytes)
			bytes = skinnedCacheVb->used;
		if (void *mapped = MapDiscard(skinnedCacheVb->buffer))
			memcpy(mapped, skinnedCacheVb->verts, bytes);
	}
	RB_UploadDynamicBuffers(&data->markMesh);
	RB_UploadDynamicBuffers(data->codeMeshPtr);
	RB_UploadDynamicBuffers(&data->glassMesh);
	Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
	RB_RenderThreadFrame();
}

bool R_HasSwapChain()
{
	return gfxvk::g_renderer != nullptr && gfxvk::g_renderer->device.swapchain.handle != VK_NULL_HANDLE;
}

// The window's new size: the targets made again around a swapchain made for it (the Direct3D build's ResizeBuffers).
void RB_ResizeBuffers()
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	R_ShutdownRenderTargets();
	GfxWindowParms wndParms;
	R_SetWndParms(&wndParms);
	wndParms.hwnd = DX(windows)[0].hwnd;
	const bool sizeChanged = !(static_cast<unsigned>(wndParms.displayWidth) == vidConfig.displayWidth
		&& static_cast<unsigned>(wndParms.displayHeight) == vidConfig.displayHeight);
	R_StoreWindowSettings(&wndParms);
	MSG msg;
	while (PeekMessageA(&msg, 0, 0, 0, PM_NOREMOVE))
	{
		if (!GetMessageA(&msg, 0, 0, 0))
			Sys_SetWin32QuitEvent();
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
	renderer->swapchainDesc.width = static_cast<uint32_t>(wndParms.displayWidth);
	renderer->swapchainDesc.height = static_cast<uint32_t>(wndParms.displayHeight);
	renderer->swapchainStale = true;  // remade before the next frame begins
	R_InitRenderTargets();
	RB_InitCodeImages();
	if (DX(resolutionCallback))
		DX(resolutionCallback)(sizeChanged);
	DX(doResizeBuffers) = false;
}

// 140735BC0, Vulkan: the faithful end-of-frame chores around the renderer's present. While a high-resolution
// screenshot is taken the frame is not presented, as in the Direct3D build; the copy of the back buffer it makes then
// is not in the Vulkan renderer yet, so the screenshot's thread is released without one (docs/vulkan-renderer.md).
void RB_SwapBuffers()
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	WebM_Capture_Frame();
	if (store_1421E2467 && store_14421181E)
		store_1407362F0();
	if (s_hiResShot.active)
		SetEvent(store_143063C80);
	else
		gfxvk::RendererPresent(renderer, Dvar_GetBool(r_vsync) || Dvar_GetBool(r_loadingScreen));
	WebM_FrameAllAutoFrames();
	if (Dvar_HasLatchedValue(r_texFilterQuality))
	{
		Dvar_MakeLatchedValueCurrent(r_texFilterQuality);
		R_DX11_ReleaseSamplerStates();
		if (DX(resolutionCallback))
			DX(resolutionCallback)(false);
	}
	if (DX(needsShaderWarming) && Dvar_GetBool(r_warmShaders))
		Material_WarmAllShaders();
	// ShowCursor keeps a count: step it to 0 (shown) or -1 (hidden)
	int wanted;
	BOOL show;
	if (!g_showCursor && !g_showGameCursor)
	{
		wanted = -1;
		show = FALSE;
	}
	else
	{
		wanted = 0;
		show = g_showCursor || g_showGameCursor;
	}
	for (int count = ShowCursor(show); count != wanted; count = ShowCursor(count < wanted))
		;
	MSG msg;
	while (PeekMessageA(&msg, 0, 0, 0, PM_NOREMOVE))
	{
		if (!GetMessageA(&msg, 0, 0, 0))
			Sys_SetWin32QuitEvent();
		g_wv.sysMsgTime = msg.time;
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
	// exclusive fullscreen lost (alt-tab): minimized, as the Direct3D build does when its swap chain left fullscreen
	if (Dvar_GetInt(r_fullscreen) == 1 && !renderer->device.exclusiveHeld)
		ShowWindow(DX(windows)[0].hwnd, SW_MINIMIZE);
	// the display's own gamma ramp back once exclusive fullscreen is gone (RB_SetGammaRamp set it while held)
	if (!renderer->device.exclusiveHeld)
		gfxvk::Win32_RestoreGammaRamp(static_cast<HWND>(renderer->device.host.window));
	// (NVIDIA stereo: the Vulkan build has no stereo handle)
	DX(nvStereoActivated) = false;
}
// 14072AF10 (MP; ZM 140728AC0, SP 1405CBFE0), Vulkan: the sampler for the state at the current
// r_texFilterQuality (vk_sampler.h: made once at start-up, so a quality change takes effect, which in the Direct3D build
// it does only for states not used yet).
void R_HW_ForceSamplerState(ID3D11DeviceContext *device, unsigned int samplerIndex, unsigned int samplerState)
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	if (gfxvk::PassState *pass = gfxvk::RendererPass(renderer, device))
		gfxvk::SetSampler(pass, samplerIndex, gfxvk::GetSampler(&renderer->samplers, static_cast<uint32_t>(Dvar_GetInt(r_texFilterQuality)), samplerState));
}

// 14072B330 (MP; ZM 140728EE0, SP 1405CC400), Vulkan: each of the pass's three state objects (vk_state.h) bound when it
// isn't the cached one, the depth-stencil state with stencil reference 0.
void R_SetState(GfxCmdBufState *state, const GfxStateBits *stateBits)
{
	gfxvk::PassState *pass = gfxvk::RendererPass(gfxvk::g_renderer, state->prim.device);
	if (state->blendState != stateBits->blendState)
	{
		if (pass != nullptr)
			gfxvk::BindState(pass, reinterpret_cast<const gfxvk::StateObject *>(stateBits->blendState), 0);
		state->blendState = stateBits->blendState;
	}
	if (state->depthStencilState != stateBits->depthStencilState)
	{
		if (pass != nullptr)
			gfxvk::BindState(pass, reinterpret_cast<const gfxvk::StateObject *>(stateBits->depthStencilState), 0);
		state->depthStencilState = stateBits->depthStencilState;
	}
	if (state->rasterizerState != stateBits->rasterizerState)
	{
		if (pass != nullptr)
			gfxvk::BindState(pass, reinterpret_cast<const gfxvk::StateObject *>(stateBits->rasterizerState), 0);
		state->rasterizerState = stateBits->rasterizerState;
	}
}
#endif
