// enhanced/gfx_vk/rb_backend.cpp: gfx_d3d/rb_backend.cpp's presentation and the render thread's uploads for the
// Vulkan renderer. RB_RenderThread itself is the enhanced build's (enhanced/gfx_d3d/rb_backend.cpp: P0008, P0009),
// with the three renderer-specific pieces it calls defined here: the frame's uploads, the swapchain's resize and
// whether there is a swapchain. The faithful versions are in src/gfx_d3d/rb_backend.cpp.
#define T6_SOURCE "gfx_d3d/rb_backend.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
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
#include "enhanced/hdr.h"
#include "enhanced/gfx_vk/engine_objects.h"
#include "enhanced/frame_timing.h"
#include "enhanced/gfx_vk/vk_win32.h"
#include "enhanced/gfx_vk/r_latency.h"
#include <string.h>

void Hdr_CopyFrame(gfx::PassState *pass, gfx::Image *destination);  // enhanced/gfx_vk/hdr_frame.cpp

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
extern ID3D11Resource *store_143063C70;
extern ID3D11Resource *store_143063C78;
extern HANDLE store_143063C80;

static bool s_frameIsHiResTile;  // P0133 (B0181): the render thread's frame draws a high-resolution screenshot's tile
void R_ShutdownRenderTargets();
void R_InitRenderTargets();
void RB_InitCodeImages();
void R_SetWndParms(GfxWindowParms *wndParms);
void R_StoreWindowSettings(const GfxWindowParms *wndParms);

namespace {

// Map with WRITE_DISCARD: the buffer's next copy, in the frame being recorded (vk_buffer.h).
void *MapDiscard(ID3D11Buffer *buffer)
{
	gfx::Renderer *renderer = gfx::g_renderer;
	return gfx::MapEngineBuffer(&renderer->buffers, reinterpret_cast<gfx::EngineBuffer *>(buffer), true, renderer->device.frameNumber);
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
	R_VkFrameDrawn();  // P0166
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
	s_frameIsHiResTile = R_HandedHiResTile();
	RB_RenderThreadFrame();
	s_frameIsHiResTile = false;
}

bool R_HasSwapChain()
{
	return gfx::g_renderer != nullptr && gfx::SwapchainReady(&gfx::g_renderer->device);
}

// The window's new size: the targets made again around a swapchain made for it (the Direct3D build's ResizeBuffers).
void RB_ResizeBuffers()
{
	gfx::Renderer *renderer = gfx::g_renderer;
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

namespace {

// A read of the back buffer asked for by another thread (R_GetBackBufferData, the screenshot command on the main
// thread). Direct3D lets that thread copy the back buffer through the immediate context under its lock; the Vulkan
// frame is the render thread's alone, so the render thread makes the copy at the end of its next frame, waits for it
// and hands it over.
struct BackBufferRead
{
	HANDLE done;           // set once `result` is the copy, or null
	volatile LONG state;   // 0 nothing asked, 1 asked, 2 being made by the render thread
	gfx::StagingTexture *result;
};
BackBufferRead s_backBufferRead;

// On the render thread, before the frame is presented: the copy, when one was asked for.
gfx::Image *BeginBackBufferRead(gfx::Renderer *renderer, gfx::StagingTexture **readback)
{
	*readback = nullptr;
	if (_InterlockedCompareExchange(&s_backBufferRead.state, 2, 1) != 1)
		return nullptr;
	gfx::PassState *pass = gfx::RendererPass(renderer, DX(context));
	const auto extent = renderer->device.swapchain.extent;
	if (pass == nullptr)
		return nullptr;
	// the back buffer is BGRA or RGBA as the surface has it: copied into an RGBA image (the Direct3D build's back
	// buffer format) on the way
	const gfx::ImageDesc desc = {gfx::IMAGE_2D, extent.width, extent.height, 1, 1, 0x1C, 1, gfx::IMAGE_SAMPLED};
	gfx::Image *copy = gfx::CreateStoreImage(&renderer->textures, &desc);
	*readback = gfx::CreateReadbackTexture(&renderer->textures, extent.width, extent.height, 0x1C);
	if (copy != nullptr && *readback != nullptr)
	{
		if (g_hdr)
			Hdr_CopyFrame(pass, copy);
		else
			gfx::CopyBackBuffer(pass, copy);
		gfx::CopyImageToStaging(pass, *readback, copy);
	}
	return copy;
}

// After it: the frame waited for and the copy handed over (null if the frame never reached the GPU).
void EndBackBufferRead(gfx::Renderer *renderer, gfx::Image *copy, gfx::StagingTexture *readback, uint32_t framesBefore)
{
	if (s_backBufferRead.state != 2)
		return;
	const bool submitted = renderer->device.frameNumber != framesBefore;
	if (submitted && readback != nullptr && copy != nullptr && gfx::WaitFrame(&renderer->device, framesBefore))
		s_backBufferRead.result = readback;
	else
	{
		s_backBufferRead.result = nullptr;
		gfx::ReleaseStagingTexture(&renderer->textures, readback, gfx::ReleaseFrame());
	}
	gfx::ReleaseEngineTexture(&renderer->textures, copy, gfx::ReleaseFrame());
	_InterlockedExchange(&s_backBufferRead.state, 0);
	SetEvent(s_backBufferRead.done);
}

}  // namespace

gfx::StagingTexture *R_VkReadBackBuffer()
{
	if (s_backBufferRead.done == nullptr)
		s_backBufferRead.done = CreateEventA(nullptr, FALSE, FALSE, nullptr);
	if (s_backBufferRead.done == nullptr)
		return nullptr;
	s_backBufferRead.result = nullptr;
	_InterlockedExchange(&s_backBufferRead.state, 1);
	// a render thread that draws no frame (none to draw, or stopped) leaves the read undone
	if (WaitForSingleObject(s_backBufferRead.done, 2000) != WAIT_OBJECT_0)
	{
		if (_InterlockedCompareExchange(&s_backBufferRead.state, 0, 1) == 1)
			return nullptr;
		WaitForSingleObject(s_backBufferRead.done, INFINITE);  // taken just now: its frame is under way
	}
	return s_backBufferRead.result;
}

// 140735BC0, Vulkan: the faithful end-of-frame chores around the renderer's present. While a high-resolution
// screenshot is taken the frame is not presented, as in the Direct3D build: the back buffer is copied into the tile
// image and its staging copy, the frame submitted without presenting and waited for (the Direct3D build's map of the
// staging copy waits for the copy; here the screenshot's thread is released only once it is made), and the next
// frame draws on into the same swapchain image.
void RB_SwapBuffers()
{
	gfx::Renderer *renderer = gfx::g_renderer;
#ifndef T6_STORE_SP  // the campaign has no livestream
	if (g_hdr)  // the capture copies the frame into target 7's image
		Hdr_UseFrameCopy();
	WebM_Capture_Frame();
	if (store_1421E2467 && store_14421181E)
		store_1407362F0();
#endif
	if (s_frameIsHiResTile)  // P0133
	{
		Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
		if (gfx::PassState *pass = gfx::RendererPass(renderer, DX(context)))
		{
			gfx::Image *tile = reinterpret_cast<gfx::Image *>(store_143063C70);
			if (g_hdr)
				Hdr_CopyFrame(pass, tile);
			else
				gfx::CopyBackBuffer(pass, tile);
			gfx::CopyImageToStaging(pass, reinterpret_cast<gfx::StagingTexture *>(store_143063C78), tile);
		}
		Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
		if (!gfx::RendererFinishUnpresented(renderer))
			Com_Printf(8, "^3The Vulkan renderer could not finish a screenshot tile's frame.\n");
		SetEvent(store_143063C80);
	}
	else
	{
		gfx::StagingTexture *readback;
		const uint32_t framesBefore = renderer->device.frameNumber;
		gfx::Image *copy = BeginBackBufferRead(renderer, &readback);
		if (g_hdr)  // P0194
		{
			Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
			Hdr_ShowFrame();
			Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
		}
		const long long start = FrameTiming_Now();
		gfx::RendererPresent(renderer, Dvar_GetBool(r_vsync) || Dvar_GetBool(r_loadingScreen));
		FrameTiming_Add(FRAME_TIMING_VK_PRESENT, start);
		FrameTiming_SubmitDrawStats(renderer->immediatePass.stats);
		renderer->immediatePass.stats = {};
		EndBackBufferRead(renderer, copy, readback, framesBefore);
	}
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
		gfx::Win32_RestoreGammaRamp(static_cast<HWND>(renderer->device.host.window));
	// (NVIDIA stereo: the Vulkan build has no stereo handle)
	DX(nvStereoActivated) = false;
}
// 14072AF10 (MP; ZM 140728AC0, SP 1405CBFE0), Vulkan: the sampler for the state at the current
// r_texFilterQuality (vk_sampler.h: made once at start-up, so a quality change takes effect, which in the Direct3D build
// it does only for states not used yet).
void R_HW_ForceSamplerState(ID3D11DeviceContext *device, unsigned int samplerIndex, unsigned int samplerState)
{
	gfx::Renderer *renderer = gfx::g_renderer;
	if (gfx::PassState *pass = gfx::RendererPass(renderer, device))
		gfx::SetSampler(pass, samplerIndex, gfx::GetSamplerIndex(&renderer->samplers, static_cast<uint32_t>(Dvar_GetInt(r_texFilterQuality)), samplerState));
}

// 14072B330 (MP; ZM 140728EE0, SP 1405CC400), Vulkan: each of the pass's three state objects (vk_state.h) bound when it
// isn't the cached one, the depth-stencil state with stencil reference 0.
void R_SetState(GfxCmdBufState *state, const GfxStateBits *stateBits)
{
	gfx::PassState *pass = gfx::RendererPass(gfx::g_renderer, state->prim.device);
	if (state->blendState != stateBits->blendState)
	{
		if (pass != nullptr)
			gfx::BindState(pass, reinterpret_cast<const gfx::StateObject *>(stateBits->blendState), 0);
		state->blendState = stateBits->blendState;
	}
	if (state->depthStencilState != stateBits->depthStencilState)
	{
		if (pass != nullptr)
			gfx::BindState(pass, reinterpret_cast<const gfx::StateObject *>(stateBits->depthStencilState), 0);
		state->depthStencilState = stateBits->depthStencilState;
	}
	if (state->rasterizerState != stateBits->rasterizerState)
	{
		if (pass != nullptr)
			gfx::BindState(pass, reinterpret_cast<const gfx::StateObject *>(stateBits->rasterizerState), 0);
		state->rasterizerState = stateBits->rasterizerState;
	}
}
#endif
