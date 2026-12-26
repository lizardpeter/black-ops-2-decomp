// enhanced/gfx_d3d/rb_backend.cpp: presenting on the flip-model swap chain (P0005; enhanced/gfx_d3d/r_init.cpp).
//
// Replaces RB_SwapBuffers and RB_RenderThread:
// - RB_SwapBuffers presents with DXGI_PRESENT_ALLOW_TEARING when the swap chain allows it, v-sync is off and the
//   window isn't in exclusive fullscreen (which tears with sync interval 0 anyway), so the frame rate isn't held to
//   the display's in a window; and since a flip-model present unbinds the back buffer, the render targets bound before
//   it are bound again after it (the renderer's state cache still believes they are);
// - RB_RenderThread resizes the swap chain's buffers with the swap chain's own flags (B0025): a flip-model swap chain
//   created with ALLOW_TEARING can't be resized without it.
// P0008 (B0024): with nothing to do, RB_RenderThread waits for its events (up to a millisecond) instead of spinning on
// Sleep(0) and zero-timeout polls.
// P0009: the render thread's frame and its idle waits are timed for com_frameTiming (enhanced/qcommon/frame_timing.cpp).
// Store build only. Everything else is the original's (src/gfx_d3d/rb_backend.cpp).
#ifdef T6_STORE
#include <d3d11.h>
#include "gfx_d3d/r_pipeline_state_store.h"  // GfxBackEndData
#define T6_SOURCE "gfx_d3d/rb_backend.cpp"

#include "enhanced/dxgi_flip.h"
#include "enhanced/frame_timing.h"
#include "enhanced/hdr.h"

#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_rendercmds.h"
#include "qcommon/threads.h"
#include "ui/ui.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "universal/win_common.h"
#include "win32/win_local.h"

#include <setjmp.h>
#include <string.h>

extern const dvar_t *r_vsync;
extern const dvar_t *r_loadingScreen;
extern const dvar_t *r_texFilterQuality;
extern const dvar_t *r_warmShaders;
extern const dvar_t *r_fullscreen;
extern const dvar_t *r_convergence;
extern int g_showCursor;
extern int g_showGameCursor;
void R_DX11_ReleaseSamplerStates();
void Material_WarmAllShaders();
extern "C" int __cdecl NvAPI_Stereo_IsActivated(void *stereoHandle, unsigned char *isStereoOn);
extern "C" int __cdecl NvAPI_Stereo_SetConvergence(void *stereoHandle, float newConvergence);
void WebM_Capture_Frame();
void store_1407362F0();
void WebM_FrameAllAutoFrames();
extern bool store_1421E2467;
extern bool store_14421181E;
extern ID3D11View *store_142C3F7D8;
extern ID3D11Resource *store_143063C70;
extern ID3D11Resource *store_143063C78;
extern HANDLE store_143063C80;

ID3D11Texture2D *Hdr_FramePicture();  // enhanced/gfx_d3d/hdr_frame.cpp

static bool s_frameIsHiResTile;  // P0133 (B0181): the render thread's frame draws a high-resolution screenshot's tile

#ifndef T6_EXPLICIT  // the Vulkan renderer presents through its own device (enhanced/gfx_vk/rb_backend.cpp)
// Presents the frame (P0005): tearing allowed when the swap chain allows it (a flip-model one), without v-sync, in a
// window; the render targets bound before a flip-model present are bound again after it.
HRESULT R_Present(IDXGISwapChain *swapChain, UINT syncInterval)
{
	UINT flags = 0;
	if (g_hdr)  // P0194: a flip-model swap chain in exclusive fullscreen too, whose buffers must be made again after a switch
	{
		static BOOL held;
		BOOL fullscreen = FALSE;
		IDXGISwapChain_GetFullscreenState(swapChain, &fullscreen, 0);
		if (fullscreen != held)
		{
			held = fullscreen;
			DX(needResizeBuffers) = true;
			return 0;
		}
	}
	if (r_flipSwapChain && r_allowTearing && syncInterval == 0)
	{
		BOOL fullscreen = FALSE;
		IDXGISwapChain_GetFullscreenState(swapChain, &fullscreen, 0);
		if (!fullscreen)
			flags = DXGI_PRESENT_ALLOW_TEARING;
	}
	ID3D11RenderTargetView *renderTarget = 0;
	ID3D11DepthStencilView *depthStencil = 0;
	if (r_flipSwapChain)
	{
		Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
		ID3D11DeviceContext_OMGetRenderTargets(DX(context), 1, &renderTarget, &depthStencil);
		Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
	}
	HRESULT hr = IDXGISwapChain_Present(swapChain, syncInterval, flags);
	if (hr >= 0)
		R_CountPresent();  // P0007
	if (r_flipSwapChain)
	{
		Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
		ID3D11DeviceContext_OMSetRenderTargets(DX(context), 1, &renderTarget, depthStencil);
		Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
		if (renderTarget)
			IUnknown_Release(renderTarget);
		if (depthStencil)
			IUnknown_Release(depthStencil);
	}
	return hr;
}

// src: Store 140735BC0 RB_SwapBuffers. Enhanced: the present goes through R_Present.
void RB_SwapBuffers()
{
#ifndef T6_STORE_SP  // Campaign has no livestream capture.
	if (g_hdr)  // the capture copies the frame into target 7's image
		Hdr_UseFrameCopy();
	WebM_Capture_Frame();
	if (store_1421E2467 && store_14421181E)
		store_1407362F0();
#endif
	if (s_frameIsHiResTile)  // P0133
	{
		Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
		ID3D11Resource *backBuffer = 0;
		if (g_hdr)
			backBuffer = (ID3D11Resource *)Hdr_FramePicture();
		else
			ID3D11View_GetResource(store_142C3F7D8, &backBuffer);
		if (backBuffer)
			ID3D11DeviceContext_ResolveSubresource(DX(context), store_143063C70, 0, backBuffer, 0,
			                                       DXGI_FORMAT_R8G8B8A8_UNORM);
		if (backBuffer)
			IUnknown_Release(backBuffer);
		ID3D11DeviceContext_CopyResource(DX(context), store_143063C78, store_143063C70);
		Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
		SetEvent(store_143063C80);
	}
	else
	{
		if (g_hdr)
			Hdr_ShowFrame();
		R_Present(DX(windows)[DX(targetWindowIndex)].swapChain,
		          Dvar_GetBool(r_vsync) || Dvar_GetBool(r_loadingScreen) ? 1 : 0);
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
	if (Dvar_GetInt(r_fullscreen) == 1)
	{
		BOOL fullscreen;
		IDXGISwapChain_GetFullscreenState(DX(swapChain), &fullscreen, 0);
		if (!fullscreen)
			ShowWindow(DX(windows)[0].hwnd, SW_MINIMIZE);
	}
	if (DX(nvStereoHandle))
	{
		unsigned char stereoActivated = 0;
		if (NvAPI_Stereo_IsActivated(DX(nvStereoHandle), &stereoActivated) == 0)
		{
			DX(nvStereoActivated) = stereoActivated != 0;
			if (DX(nvStereoActivated))
				NvAPI_Stereo_SetConvergence(DX(nvStereoHandle), Dvar_GetFloat(r_convergence));
			return;
		}
	}
	DX(nvStereoActivated) = false;
}

#endif  // !T6_EXPLICIT

// ---- the render thread ---------------------------------------------------------------------------------------------
extern HANDLE store_144070008;
extern HANDLE store_144070048;
extern void *s_renderThreadBackEndData;
extern "C" int alwaysfails;  // universal/assertive.cpp: always 0; the engine's D3D calls loop do { } while (alwaysfails)
void RB_RenderThreadFrame();
struct GfxMeshData;
void RB_UploadDynamicBuffers(GfxMeshData *mesh);  // 140736BA0, src/gfx_d3d/rb_backend.cpp
void R_Init();
void R_ShutdownInternal();
void R_ShutdownRenderTargets();
void R_InitRenderTargets();
void RB_InitCodeImages();
[[noreturn]] void Com_ErrorAbort();
void SCR_UpdateScreen();
void R_SetWndParms(GfxWindowParms *wndParms);
void R_StoreWindowSettings(const GfxWindowParms *wndParms);
void R_SetupSwapChainDesc(DXGI_SWAP_CHAIN_DESC *swapChainDesc, const GfxWindowParms *wndParms);
bool Sys_RendererWaitForWork(HANDLE request1, HANDLE request2);  // enhanced/qcommon/threads.cpp
void RB_RenderThreadDrawFrame();
void RB_ResizeBuffers();
bool R_HasSwapChain();

// The frame's signal, taken by Sys_RendererWaitForWork: the next pass draws the frame without polling for it
// (a static, so a longjmp back to the loop's recovery point keeps it)
static bool s_frameSignalled;

// The frame's uploads before it is drawn, and the swap chain's resize: the renderer's own (the Vulkan renderer's are in
// enhanced/gfx_vk/rb_backend.cpp); the loop below is shared.
#ifndef T6_EXPLICIT
bool R_HasSwapChain()
{
	return DX(swapChain) != 0;
}

void RB_RenderThreadDrawFrame()
{
	Sys_EnterCriticalSection(CRITSECT_DXCONTEXT);
	char *data = (char *)s_renderThreadBackEndData;
	GfxVertexBufferState *skinnedCacheVb = ((GfxBackEndData *)data)->skinnedCacheVb;
	if (skinnedCacheVb->buffer)
	{
		int bytes = skinnedCacheVb->total;
		if (skinnedCacheVb->used < bytes)
			bytes = skinnedCacheVb->used;
		ID3D11DeviceContext *context = DX(context);
		ID3D11Buffer *buffer = skinnedCacheVb->buffer;
		D3D11_MAPPED_SUBRESOURCE mapped;
		do
			ID3D11DeviceContext_Map(context, buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		while (alwaysfails);
		memcpy(mapped.pData, ((GfxBackEndData *)data)->skinnedCacheVb->verts, bytes);
		ID3D11DeviceContext_Unmap(DX(context), ((GfxBackEndData *)data)->skinnedCacheVb->buffer, 0);
	}
	RB_UploadDynamicBuffers((GfxMeshData *)(data + 0x122C10));
	RB_UploadDynamicBuffers(*(GfxMeshData **)(data + 0x122C00));
	RB_UploadDynamicBuffers((GfxMeshData *)(data + 0x122C50));
	Sys_LeaveCriticalSection(CRITSECT_DXCONTEXT);
	s_frameIsHiResTile = R_HandedHiResTile();
	RB_RenderThreadFrame();
	s_frameIsHiResTile = false;
}

// src: RB_ResizeBuffers (inlined in RB_RenderThread). Enhanced: ResizeBuffers with the flags the swap chain was
// created with, read back from it (B0025, P0007).
void RB_ResizeBuffers()
{
	if (g_hdr)
		Hdr_ReleaseFrame();
	R_ShutdownRenderTargets();
	if (DX(backBuffer))
	{
		IUnknown_Release(DX(backBuffer));
		DX(backBuffer) = 0;
	}
	GfxWindowParms wndParms;
	R_SetWndParms(&wndParms);
	wndParms.hwnd = DX(windows)[0].hwnd;
	bool sizeChanged = !((unsigned int)wndParms.displayWidth == vidConfig.displayWidth
	                     && (unsigned int)wndParms.displayHeight == vidConfig.displayHeight);
	DXGI_SWAP_CHAIN_DESC swapChainDesc;
	R_SetupSwapChainDesc(&swapChainDesc, &wndParms);
	// the flags the swap chain was made with (ResizeBuffers can't add or remove the waitable or tearing flag), even
	// if r_fullscreen changed since: the description would now ask for other ones (B0025, P0007)
	DXGI_SWAP_CHAIN_DESC current;
	if (IDXGISwapChain_GetDesc(DX(swapChain), &current) >= 0)
		swapChainDesc.Flags = current.Flags;
	R_StoreWindowSettings(&wndParms);
	MSG msg;
	while (PeekMessageA(&msg, 0, 0, 0, PM_NOREMOVE))
	{
		if (!GetMessageA(&msg, 0, 0, 0))
			Sys_SetWin32QuitEvent();
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
	IDXGISwapChain_ResizeBuffers(DX(swapChain), swapChainDesc.BufferCount, swapChainDesc.BufferDesc.Width,
	                             swapChainDesc.BufferDesc.Height, swapChainDesc.BufferDesc.Format,
	                             swapChainDesc.Flags);
	R_InitRenderTargets();
	RB_InitCodeImages();
	if (DX(resolutionCallback))
		DX(resolutionCallback)(sizeChanged);
	DX(doResizeBuffers) = false;
}

#endif  // !T6_EXPLICIT

// src: Store 140736CD0 RB_RenderThread. Enhanced: its resize (RB_ResizeBuffers above), and with nothing to do it
// blocks in Sys_RendererWaitForWork (P0008) where the original yielded with Sleep(0) and polled again.
void RB_RenderThread(unsigned int threadContext)
{
	for (;;)
	{
		jmp_buf *abortframe = (jmp_buf *)Sys_GetValue(2);
		if (setjmp(*abortframe))
		{
			if (r_glob.isRenderingRemoteUpdate)
			{
				r_glob.isRenderingRemoteUpdate = false;
				r_glob.screenUpdateNotify = 1;
				s_renderThreadBackEndData = 0;
				continue;
			}
			if (s_renderThreadBackEndData)
				Com_ErrorAbort();
			continue;
		}
		for (;;)
		{
			Sys_RendererRunning();
			if (s_frameSignalled || Sys_RendererWorkPending())
			{
				s_frameSignalled = false;
				s_renderThreadBackEndData = Sys_TakeRendererData();
				if (s_renderThreadBackEndData)
				{
					long long start = FrameTiming_Now();
					RB_RenderThreadDrawFrame();
					FrameTiming_Add(FRAME_TIMING_RENDER_FRAME, start);
				}
				s_renderThreadBackEndData = 0;
			}
			else if (WaitForSingleObject(store_144070008, 0) == WAIT_OBJECT_0)
			{
				R_Init();
				WaitForSingleObject(store_144070008, INFINITE);
				ResetEvent(store_144070008);
			}
			else if (WaitForSingleObject(store_144070048, 0) == WAIT_OBJECT_0)
			{
				R_ShutdownInternal();
				ResetEvent(store_144070048);
			}
			else if (!DX(doResizeBuffers))
			{
				long long start = FrameTiming_Now();
				s_frameSignalled = Sys_RendererWaitForWork(store_144070008, store_144070048);  // P0008
				FrameTiming_Add(FRAME_TIMING_RENDER_IDLE, start);
			}
			else if (DX(windows)[0].hwnd && R_HasSwapChain())
			{
				RB_ResizeBuffers();
			}
			if (r_glob.remoteScreenUpdateNesting)
			{
				r_glob.screenUpdateNotify = 1;
				r_glob.isRenderingRemoteUpdate = true;
				do
					SCR_UpdateScreen();
				while (r_glob.remoteScreenUpdateNesting);
				r_glob.isRenderingRemoteUpdate = false;
				r_glob.screenUpdateNotify = 1;
			}
		}
	}
}
#endif
