// enhanced/gfx_d3d/r_init.cpp: a flip-model swap chain with at most one frame queued (P0005).
//
// Replaces the swap chain's description (14071E360) and the device's creation (R_CreateDeviceInternal):
// - the swap chain is DXGI_SWAP_EFFECT_FLIP_DISCARD, which lets Windows hand the game's buffers straight to the display
//   (independent flip) in fullscreen and in a borderless window covering the monitor, instead of copying them through
//   the compositor (the original's DISCARD is the blit model);
// - tearing is allowed when DXGI supports it (DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING), so r_vsync 0 runs uncapped or with
//   VRR in a window too (rb_backend.cpp presents with DXGI_PRESENT_ALLOW_TEARING);
// - the device queues at most one frame (IDXGIDevice1::SetMaximumFrameLatency(1)): Present waits instead of letting
//   the game run up to three frames ahead of the display;
// - a system that refuses the flip-model swap chain gets the original one.
// P0007 adds the swap chain's frame-latency waitable object (IDXGISwapChain2, latency 1), which the main thread waits on
// before its frame reads input (R_WaitForFrameLatency below; enhanced/qcommon/common.cpp).
// Exclusive fullscreen (r_fullscreen 1) keeps the original's blit-model swap chain: Direct3D 11 refuses exclusive
// fullscreen for a waitable swap chain (the window kept minimizing itself), and a flip-model swap chain there is
// shown unscaled at its buffers' size where the blit model stretched it to the display mode. A change of r_fullscreen
// restarts the renderer (R_CheckVidRestartDvars), so each swap chain is made for one of the two. P0005's device latency
// of one frame applies to both.
// P0031 (B0126, B0127, B0128): R_PreCreateWindow bounds r_mode's list, frees what it allocates and fails clearly without
// DXGI, and the device it chooses the adapter with is the renderer's: R_CreateDeviceInternal makes only the swap chain.
// Store build only. Everything else is the original's (src/gfx_d3d/r_init.cpp).
#ifdef T6_STORE
#define T6_SOURCE "gfx_d3d/r_init.cpp"

#include "enhanced/display_mode_select.h"
#include "enhanced/dxgi_flip.h"
#include "enhanced/hdr.h"
#include "enhanced/win_display.h"

#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_nvapi.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_local.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const dvar_t *r_aaSamples;
extern const dvar_t *r_aaSamplesMax;
extern const dvar_t *r_shaderWarming;
extern const dvar_t *r_txaaSupported;
extern "C" const IID IID_IDXGIFactory1;
extern "C" const IID IID_IDXGIDevice1;
extern "C" const IID IID_IDXGIAdapter1;
extern "C" int __cdecl NvAPI_Initialize();
extern "C" int __cdecl NvAPI_D3D11_CreateDeviceAndSwapChain(
	IDXGIAdapter1 *adapter, D3D_DRIVER_TYPE driverType, void *software, UINT flags,
	const D3D_FEATURE_LEVEL *featureLevels, UINT featureLevelCount, UINT sdkVersion,
	const DXGI_SWAP_CHAIN_DESC *swapChainDesc, IDXGISwapChain **swapChain, ID3D11Device **device,
	D3D_FEATURE_LEVEL *featureLevel, ID3D11DeviceContext **immediateContext, int *supportedLevel);
extern "C" int __cdecl NvAPI_Stereo_CreateHandleFromIUnknown(void *device, void **stereoHandle);
extern "C" int __cdecl NvAPI_Stereo_IsActivated(void *stereoHandle, unsigned char *isStereoOn);
extern "C" int __cdecl TxaaOpenDX(TxaaCtxDX *ctx, ID3D11Device *device, ID3D11DeviceContext *context);
void R_SetFullscreenOutput();

T6_STATIC const D3D_FEATURE_LEVEL s_featureLevels[3] T6_AT("", "s_featureLevels");
T6_STATIC const UINT s_constBufferSizes[4] T6_AT("", "s_constBufferSizes");

// DXGI 1.5's factory and DXGI 1.3's swap chain (not in the exe's dxguid)
static const IID IID_IDXGISwapChain2_Enhanced = {0xA8BE2AC4, 0x199F, 0x4946, {0xB3, 0x31, 0x79, 0x59, 0x9F, 0xB9, 0x8D, 0xE7}};
static const IID IID_IDXGIFactory5_Enhanced = {0x7632E1F5, 0xEE65, 0x4DCA, {0x87, 0xFD, 0x84, 0xCD, 0x75, 0xF8, 0x83, 0x8D}};

bool r_flipModel = true;  // both Store builds present through the enhanced RB_SwapBuffers (P0005)
bool r_allowTearing;
bool r_flipSwapChain;  // the current swap chain is flip model (false: the original blit model)
bool r_latencyWaitable = true;
static bool s_tearingChecked;
static bool s_nvapiFallback;
// P0031: whether NVAPI made the device dx keeps (R_PreCreateWindow's, or R_CreateDeviceInternal's own when there is
// none), and whether R_CreateDeviceInternal has set that device up (stereo, multisampling, TXAA): once per device.
static bool s_deviceByNvAPI;
static bool s_deviceSetUp;

#ifndef T6_EXPLICIT  // the Vulkan renderer asks no DXGI factory (enhanced/gfx_vk/r_init.cpp)
// Whether DXGI can present with tearing (IDXGIFactory5::CheckFeatureSupport(PRESENT_ALLOW_TEARING)); false with a
// factory older than DXGI 1.5. Asked once.
bool R_CheckTearingSupport()
{
	if (s_tearingChecked)
		return r_allowTearing;
	s_tearingChecked = true;
	IDXGIFactory1 *factory = 0;
	if (CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&factory) < 0 || !factory)
		return r_allowTearing = false;
	void *factory5 = 0;
	BOOL allowTearing = FALSE;
	if (IUnknown_QueryInterface(factory, &IID_IDXGIFactory5_Enhanced, &factory5) >= 0 && factory5)
	{
		if (IDXGIFactory5_CheckFeatureSupport(factory5, DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowTearing,
		                                      sizeof(allowTearing)) < 0)
			allowTearing = FALSE;
		IUnknown_Release(factory5);
	}
	IUnknown_Release(factory);
	return r_allowTearing = allowTearing != FALSE;
}

#endif  // !T6_EXPLICIT

// The next description down, from now on, after the system refused this one: without the waitable object first (before
// Windows 8.1), then the original blit model.
static void R_FallBack(DXGI_SWAP_CHAIN_DESC *swapChainDesc)
{
	if (swapChainDesc->Flags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT)
	{
		r_latencyWaitable = false;
		swapChainDesc->Flags &= ~(UINT)DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
		return;
	}
	R_UseBlitModel(swapChainDesc);
}

// The original blit-model description, from now on (the system refused the flip model).
void R_UseBlitModel(DXGI_SWAP_CHAIN_DESC *swapChainDesc)
{
	r_flipModel = false;
	r_allowTearing = false;
	r_latencyWaitable = false;
	swapChainDesc->SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	swapChainDesc->Flags &= ~(UINT)(DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING | DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT);
}

#ifndef T6_EXPLICIT  // the Vulkan renderer's is its own (enhanced/gfx_vk/r_init.cpp)
bool Hdr_SetSignal(IDXGISwapChain *swapChain);  // enhanced/gfx_d3d/hdr_frame.cpp
static DXGI_RATIONAL R_FullscreenRefreshRate(UINT width, UINT height);  // P0034, below
static void R_UpdateDisplayRefreshRate();

// src: Store 14071E360. Enhanced: DXGI_SWAP_EFFECT_FLIP_DISCARD (two buffers, as before), and tearing allowed when DXGI
// supports it. Used for the swap chain's creation and for every resize of its buffers. In exclusive fullscreen the
// description carries the refresh rate to ask for (P0034, B0131: the original's is 0/0, DXGI's choice).
void R_SetupSwapChainDesc(DXGI_SWAP_CHAIN_DESC *swapChainDesc, const GfxWindowParms *wndParms)
{
	DX(multiSampleType) = s_nvapiFallback ? 1 : Dvar_GetInt(r_aaSamples);
	DX(multiSampleQuality) = 0;
	if (DX(multiSampleType) == 16)
	{
		DX(multiSampleType) = 4;
		DX(multiSampleQuality) = 16;
	}
	memset(swapChainDesc, 0, sizeof(*swapChainDesc));
	swapChainDesc->BufferDesc.Width = wndParms->displayWidth;
	swapChainDesc->BufferDesc.Height = wndParms->displayHeight;
	swapChainDesc->BufferDesc.Format = g_hdr ? static_cast<DXGI_FORMAT>(24) : DXGI_FORMAT_R8G8B8A8_UNORM;  // P0194: R10G10B10A2_UNORM
	swapChainDesc->SampleDesc.Count = 1;
	swapChainDesc->BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc->BufferCount = 2;
	swapChainDesc->OutputWindow = wndParms->hwnd;
	swapChainDesc->Windowed = TRUE;
	swapChainDesc->Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
	if (wndParms->fullscreen)
		swapChainDesc->BufferDesc.RefreshRate = R_FullscreenRefreshRate(wndParms->displayWidth, wndParms->displayHeight);
	// exclusive fullscreen keeps the original's swap chain (see the top of this file); an HDR one is flip model always
	if (r_flipModel && (!wndParms->fullscreen || g_hdr))
	{
		swapChainDesc->SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
		if (R_CheckTearingSupport())
			swapChainDesc->Flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
		if (r_latencyWaitable)
			swapChainDesc->Flags |= DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
	}
}
#endif  // !T6_EXPLICIT

// ---- P0007: the frame-latency waitable object ------------------------------------------------------------------------
static HANDLE s_frameLatencyWaitable;        // the swap chain's waitable object, or 0 (no waits)
static volatile long s_presentCount;         // presents on that swap chain (render thread)
static long s_waitedPresentCount;            // presents waited for (main thread)
static volatile bool s_resyncFrameLatency;   // a wait timed out: take every pending signal, then count again

// The new swap chain's waitable object, with at most one frame queued (IDXGISwapChain2::SetMaximumFrameLatency;
// IDXGIDevice1's doesn't apply to a waitable swap chain). The counts start again. Without one (a swap chain created
// without the waitable flag, or no IDXGISwapChain2), the main thread doesn't wait.
void R_AcquireFrameLatencyWaitable(bool waitableSwapChain)
{
	if (s_frameLatencyWaitable)
		CloseHandle(s_frameLatencyWaitable);
	s_frameLatencyWaitable = 0;
	s_presentCount = 0;
	s_waitedPresentCount = 0;
	s_resyncFrameLatency = false;
	if (!waitableSwapChain || !DX(swapChain))
		return;
	void *swapChain2 = 0;
	if (IUnknown_QueryInterface(DX(swapChain), &IID_IDXGISwapChain2_Enhanced, &swapChain2) < 0 || !swapChain2)
		return;
	IDXGISwapChain2_SetMaximumFrameLatency(swapChain2, 1);
	s_frameLatencyWaitable = IDXGISwapChain2_GetFrameLatencyWaitableObject(swapChain2);
	IUnknown_Release(swapChain2);
}

void R_CountPresent()
{
	if (s_frameLatencyWaitable)
		InterlockedIncrement(&s_presentCount);
}

// How long one wait may take before it counts as a missed signal: two refresh periods, at least 50 ms
static DWORD R_FrameLatencyTimeout()
{
	DWORD timeout = 50;
	if (vidConfig.displayFrequency)
	{
		DWORD periods = (2000 + vidConfig.displayFrequency - 1) / vidConfig.displayFrequency;
		if (periods > timeout)
			timeout = periods > 1000 ? 1000 : periods;
	}
	return timeout;
}

// Waits once for each present counted since the last wait (ghosts-decomp's P0004). With latency 1 the wait for present
// p returns once present p-1 has been displayed, so one frame stays queued while this frame's input is read. Frames
// that weren't presented are never waited for, and the presents of the render thread's loading screens are paired up
// afterwards (their waits return at once). A wait that times out leaves its signal unaccounted for, which would let
// one more frame queue up, so the next frame takes every pending signal instead of counting (that frame may wait up
// to one refresh longer, once).
void R_WaitForFrameLatency()
{
	HANDLE waitable = s_frameLatencyWaitable;
	if (!waitable)
		return;
	long presented = s_presentCount;
	if (s_resyncFrameLatency)
	{
		s_resyncFrameLatency = false;
		while (WaitForSingleObject(waitable, 0) == WAIT_OBJECT_0)
			;
		s_waitedPresentCount = presented;
		return;
	}
	DWORD timeout = R_FrameLatencyTimeout();
	while (s_waitedPresentCount != presented)
	{
		++s_waitedPresentCount;
		if (WaitForSingleObject(waitable, timeout) != WAIT_OBJECT_0)
		{
			s_waitedPresentCount = presented;
			s_resyncFrameLatency = true;
			return;
		}
	}
}

#ifndef T6_EXPLICIT  // the Vulkan renderer makes its own device (enhanced/gfx_vk/r_init.cpp)
// P0031: a device on the adapter R_PreCreateWindow chose (dx.adapterIndex), made as R_PreCreateWindow makes one (through
// NVAPI on NVIDIA's, feature level 10_0 or above), for when dx has none (R_CreateDeviceInternal).
static HRESULT R_CreateAdapterDevice()
{
	IDXGIFactory1 *factory;
	HRESULT hr = CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&factory);
	if (hr < 0)
		return hr;
	IDXGIAdapter1 *adapter;
	hr = IDXGIFactory1_EnumAdapters1(factory, DX(adapterIndex), &adapter);
	IUnknown_Release(factory);
	if (hr < 0)
		return hr;
	ID3D11Device *device = nullptr;
	ID3D11DeviceContext *context = nullptr;
	D3D_FEATURE_LEVEL featureLevel = static_cast<D3D_FEATURE_LEVEL>(0);
	bool byNvAPI = false;
	if (DX(vendorId) == 0x10DE)
	{
		if (!DX(nvInitialized))
			DX(nvInitialized) = NvAPI_Initialize() == 0;
		int supportedLevel = 0;
		const int status = NvAPI_D3D11_CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, s_featureLevels, 3,
		                                            D3D11_SDK_VERSION, &device, &featureLevel, &context,
		                                            &supportedLevel);
		hr = status == 0 && supportedLevel >= 1 ? 0 : -1;
		byNvAPI = !r_nvapiDeviceFallback;
	}
	else
	{
		hr = D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, s_featureLevels, 3, D3D11_SDK_VERSION,
		                       &device, &featureLevel, &context);
	}
	IUnknown_Release(adapter);
	if (hr >= 0 && featureLevel < D3D_FEATURE_LEVEL_10_0)
		hr = -1;
	if (hr < 0)
	{
		if (device)
			IUnknown_Release(device);
		if (context)
			IUnknown_Release(context);
		return hr;
	}
	DX(device) = device;
	DX(context) = context;
	s_deviceByNvAPI = byNvAPI;
	s_deviceSetUp = false;
	return 0;
}

// E_NOINTERFACE: what a DXGI step that succeeded but gave no object counts as (B0022)
static const HRESULT R_NO_INTERFACE = static_cast<HRESULT>(0x80004002u);

// src: Store 14071FEA0 R_CreateDeviceInternal. Enhanced: when the flip-model swap chain can't be made, it's made again
// with the next description down (without the waitable object, then the original swap chain); the device queues at
// most one frame; and the waitable object is taken (P0007). The device is the one R_PreCreateWindow kept, on the
// adapter it chose, and only the swap chain is made here (P0031, B0127): the original released that device and made
// a second one, on the default adapter (D3D11CreateDeviceAndSwapChain with no adapter) whichever adapter it chose.
HRESULT R_CreateDeviceInternal(HWND hwnd, int behaviorFlags, DXGI_SWAP_CHAIN_DESC *swapChainDesc,
                               const GfxWindowParms *wndParms)
{
	swapChainDesc->OutputWindow = hwnd;
	if (DX(vendorId) == 0x1002)
		DX(needsShaderWarming) = true;
	r_shaderWarming = _Dvar_RegisterBool("r_shaderWarming", DX(vendorId) == 0x1002, 0, "");
	DX(needsShaderWarming) = Dvar_GetBool(r_shaderWarming);
	DX(adapterFullscreenWidth) = GetSystemMetrics(SM_CXSCREEN);
	DX(adapterFullscreenHeight) = GetSystemMetrics(SM_CYSCREEN);
	// B0127 (P0031): the renderer's device is the one R_PreCreateWindow chose the adapter with (or this function's own,
	// from an earlier attempt R_Init retries), on that adapter: no second device. Only when there is none (dx keeps a
	// context R_Shutdown left) is one made here, on the same adapter.
	if (!DX(device))
	{
		if (DX(context))
			IUnknown_Release(DX(context));
		DX(context) = nullptr;
		const HRESULT made = R_CreateAdapterDevice();
		if (made < 0)
			return made;
	}
	if (!s_deviceSetUp)
	{
		if (DX(vendorId) == 0x10DE && s_deviceByNvAPI)
		{
			if (NvAPI_Stereo_CreateHandleFromIUnknown(DX(device), &DX(nvStereoHandle)) == 0)
			{
				unsigned char stereoOn = 0;
				NvAPI_Stereo_IsActivated(DX(nvStereoHandle), &stereoOn);
				DX(nvStereoActivated) = stereoOn != 0;
			}
			else
			{
				DX(nvStereoActivated) = false;
			}
			UINT qualityLevels;
			ID3D11Device_CheckMultisampleQualityLevels(DX(device), swapChainDesc->BufferDesc.Format, 4, &qualityLevels);
			if (qualityLevels > 16)
				Dvar_SetInt(r_aaSamplesMax, 16);
			if (TxaaOpenDX(&DX(txaaCtx), DX(device), DX(context)) == 0)
				Dvar_SetBool(r_txaaSupported, true);
		}
		else if (DX(vendorId) == 0x10DE)
		{
			// NVAPI is unavailable: the settings selected for the NVIDIA path can request unsupported multisampled
			// render targets.
			s_nvapiFallback = true;
			DX(multiSampleType) = 1;
			DX(multiSampleQuality) = 0;
			DX(nvStereoActivated) = false;
		}
		s_deviceSetUp = true;
	}

	// The swap chain, on the device's own factory: flip model, the next description down when it's refused (P0005)
	// B0022: each step's result is checked (the original went on with whatever the failed call left)
	IDXGIDevice1 *dxgiDevice = nullptr;
	IDXGIAdapter1 *adapter = nullptr;
	IDXGIFactory1 *factory = nullptr;
	HRESULT hr = IUnknown_QueryInterface(DX(device), &IID_IDXGIDevice1, (void **)&dxgiDevice);
	if (hr >= 0 && !dxgiDevice)
		hr = R_NO_INTERFACE;
	if (hr < 0)
	{
		DX(swapChain) = nullptr;
		return hr;
	}
	IDXGIDevice1_SetMaximumFrameLatency(dxgiDevice, 1);  // at most one frame queued for the display
	hr = IDXGIObject_GetParent(dxgiDevice, &IID_IDXGIAdapter1, (void **)&adapter);
	if (hr >= 0 && !adapter)
		hr = R_NO_INTERFACE;
	if (hr >= 0)
		hr = IDXGIObject_GetParent(adapter, &IID_IDXGIFactory1, (void **)&factory);
	if (hr >= 0 && !factory)
		hr = R_NO_INTERFACE;
	if (hr >= 0 && Hdr_Wanted(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)))  // P0194
	{
		g_hdr = true;  // for the description
		DXGI_SWAP_CHAIN_DESC hdrDesc;
		R_SetupSwapChainDesc(&hdrDesc, wndParms);
		hdrDesc.OutputWindow = hwnd;
		const bool made = r_flipModel && IDXGIFactory1_CreateSwapChain(factory, DX(device), &hdrDesc, &DX(swapChain)) >= 0;
		if (made && Hdr_SetSignal(DX(swapChain)))
		{
			*swapChainDesc = hdrDesc;
		}
		else if (made)
		{
			IUnknown_Release(DX(swapChain));
			DX(swapChain) = nullptr;
		}
		Hdr_Settled(DX(swapChain) != nullptr);
	}
	if (hr >= 0)
	{
		if (!g_hdr)
			hr = IDXGIFactory1_CreateSwapChain(factory, DX(device), swapChainDesc, &DX(swapChain));
		while (hr < 0 && swapChainDesc->SwapEffect == DXGI_SWAP_EFFECT_FLIP_DISCARD)
		{
			R_FallBack(swapChainDesc);
			hr = IDXGIFactory1_CreateSwapChain(factory, DX(device), swapChainDesc, &DX(swapChain));
		}
		if (hr >= 0)
			IDXGIFactory1_MakeWindowAssociation(factory, hwnd, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER
			                                                       | DXGI_MWA_NO_PRINT_SCREEN);
		IUnknown_Release(factory);
	}
	if (adapter)
		IUnknown_Release(adapter);
	IUnknown_Release(dxgiDevice);
	if (hr < 0)
	{
		DX(swapChain) = nullptr;
		return hr;
	}
	r_flipSwapChain = swapChainDesc->SwapEffect == DXGI_SWAP_EFFECT_FLIP_DISCARD;
	R_AcquireFrameLatencyWaitable((swapChainDesc->Flags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) != 0);

	bool nativeIsValid = false;
	bool haveMonitor = false;
	if (DX(swapChain))
	{
		// B0022: no containing output (DXGI_ERROR_NOT_FOUND: the window is on no output of this adapter) leaves the
		// system metrics below, as a failed GetMonitorInfoA does
		IDXGIOutput *output = nullptr;
		DXGI_OUTPUT_DESC outputDesc;
		const bool haveOutput = IDXGISwapChain_GetContainingOutput(DX(swapChain), &output) >= 0 && output
		                        && IDXGIOutput_GetDesc(output, &outputDesc) >= 0;
		if (output)
			IUnknown_Release(output);
		MONITORINFO monitorInfo;
		monitorInfo.cbSize = sizeof(monitorInfo);
		if (haveOutput && GetMonitorInfoA(outputDesc.Monitor, &monitorInfo))
		{
			DX(adapterNativeWidth) = monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left;
			DX(adapterNativeHeight) = monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top;
			nativeIsValid = true;
			haveMonitor = true;
		}
	}
	if (!haveMonitor)
	{
		DX(adapterNativeWidth) = GetSystemMetrics(SM_CXSCREEN);
		DX(adapterNativeHeight) = GetSystemMetrics(SM_CYSCREEN);
		nativeIsValid = DX(adapterNativeWidth) > 0 && DX(adapterNativeHeight) > 0;
	}
	DX(adapterNativeIsValid) = nativeIsValid;

	if (wndParms->fullscreen)
		R_SetFullscreenOutput();
	R_UpdateDisplayRefreshRate();  // P0034
	// B0022: the window is minimized only when the swap chain says it isn't fullscreen (a failed query says nothing)
	BOOL fullscreen = FALSE;
	const bool fullscreenKnown = IDXGISwapChain_GetFullscreenState(DX(swapChain), &fullscreen, 0) >= 0;
	if (fullscreenKnown && !fullscreen && wndParms->fullscreen)
		ShowWindow(wndParms->hwnd, SW_MINIMIZE);

	D3D11_BUFFER_DESC bufferDesc;
	bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	bufferDesc.MiscFlags = 0;
	bufferDesc.StructureByteStride = 0;
	for (int i = 0; i < 4; i++)
	{
		bufferDesc.ByteWidth = s_constBufferSizes[i];
		ID3D11Device_CreateBuffer(DX(device), &bufferDesc, 0, &DX(constBuffer)[i]);
	}
	ID3D11DeviceContext_VSSetConstantBuffers(DX(context), 0, 4, DX(constBuffer));
	ID3D11DeviceContext_PSSetConstantBuffers(DX(context), 0, 4, DX(constBuffer));
	return hr;
}
#endif  // !T6_EXPLICIT
#ifndef T6_EXPLICIT  // the Vulkan renderer lists the monitors' modes without DXGI (enhanced/gfx_vk/r_init.cpp)
// P0031: R_PreCreateWindow without its three bugs, and the device it chooses the adapter with kept as the renderer's.
extern "C" const dvar_t *store_r_monitorCount;  // 1427E7008
const dvar_t *_Dvar_RegisterEnum(const char *dvarName, const char **valueList, int defaultIndex, unsigned int flags);
void R_ValidateModeDvar(bool external);
[[noreturn]] void R_FatalInitError();  // 14071E350 (its message parameter dropped: src/gfx_d3d/r_init_store.cpp)
extern const dvar_t *r_mode;
extern const dvar_t *r_monitor;
extern const dvar_t *r_defaultMode;
int R_CompareModes(const void *a, const void *b);

static const int R_MODE_LIST_MAX = 512;  // r_mode's and each r_mode%i's table hold 512 names and the null after them

// The console's line for what R_PreCreateWindow left out or why it stops: the Store exes compiled Com_PrintError out,
// so it goes to the console that prints again (enhanced/client/cl_console.cpp, P0026), in both builds.
#define R_DISPLAY_MODE_PRINT(...) Com_Printf(8, __VA_ARGS__)

[[noreturn]] static void R_DisplayModeFatal(const char *why)
{
	R_DISPLAY_MODE_PRINT("^1%s\n", why);
	(void)why;
	R_FatalInitError();
}

// The r_mode strings of a list of unique modes, as the original's (src/gfx_d3d/r_init_store.cpp R_BuildModeNames)
static int R_BuildModeNames(const int (*modes)[2], int modeCount, const char **names, char **text)
{
	int defaultMode = 0;
	int i = 0;
	for (; i < modeCount; ++i)
	{
		names[i] = *text;
		*text += sprintf(*text, "%ix%i", modes[i][0], modes[i][1]) + 1;
		if (modes[defaultMode][0] < 640 || modes[defaultMode][1] < 480)
			defaultMode = i;
	}
	names[i] = nullptr;
	return defaultMode;
}

// The unique sizes of 800 x 600 or more among an output's modes, added to the list while it has room (B0126: the
// original's had no bound). Returns how many it had no room for.
static int R_AddUniqueModes(unsigned int monitor, int (*modes)[2], int *modeCount)
{
	int dropped = 0;
	for (unsigned int i = 0; i < DX(displayModeCount)[monitor]; ++i)
	{
		const int width = static_cast<int>(DX(displayModes)[monitor][i].Width);
		const int height = static_cast<int>(DX(displayModes)[monitor][i].Height);
		int j = 0;
		while (j < *modeCount && !(modes[j][0] == width && modes[j][1] == height))
			++j;
		if (j == *modeCount && width >= 800 && height >= 600)
		{
			if (*modeCount == R_MODE_LIST_MAX)
			{
				++dropped;
				continue;
			}
			modes[*modeCount][0] = width;
			modes[*modeCount][1] = height;
			++*modeCount;
		}
	}
	return dropped;
}

// By width, height, then refresh rate (as the ratio it is), scanline order, scaling and format: a size's modes adjacent,
// its highest rate last (DisplayModes_TakeBySize's order)
static int R_CompareModesByRate(const void *a, const void *b)
{
	const DXGI_MODE_DESC *x = static_cast<const DXGI_MODE_DESC *>(a);
	const DXGI_MODE_DESC *y = static_cast<const DXGI_MODE_DESC *>(b);
	if (x->Width != y->Width)
		return x->Width < y->Width ? -1 : 1;
	if (x->Height != y->Height)
		return x->Height < y->Height ? -1 : 1;
	// the rates as the ratios they are; one with no denominator counts as below every other
	const DXGI_RATIONAL &p = x->RefreshRate, &q = y->RefreshRate;
	if ((p.Denominator == 0) != (q.Denominator == 0))
		return p.Denominator == 0 ? -1 : 1;
	if (p.Denominator != 0)
	{
		const unsigned long long lhs = 1ull * p.Numerator * q.Denominator, rhs = 1ull * q.Numerator * p.Denominator;
		if (lhs != rhs)
			return lhs < rhs ? -1 : 1;
	}
	if (x->ScanlineOrdering != y->ScanlineOrdering)
		return x->ScanlineOrdering < y->ScanlineOrdering ? -1 : 1;
	if (x->Scaling != y->Scaling)
		return x->Scaling < y->Scaling ? -1 : 1;
	return x->Format < y->Format ? -1 : x->Format > y->Format ? 1 : 0;
}

// Each output's monitor and desktop size, for its default mode (B0130)
static HMONITOR s_outputMonitor[8];
static int s_outputDesktop[8][2];
// r_mode's index for the game monitor's native size (R_PreCreateWindow), R_ValidateModeDvar's default
static int s_nativeMode;

static int R_FindMode(const int (*modes)[2], int modeCount, int width, int height)
{
	for (int i = 0; i < modeCount; ++i)
		if (modes[i][0] == width && modes[i][1] == height)
			return i;
	return -1;
}

// The default mode for an output: its monitor's native size (Sys_MonitorNativeSize), else its desktop size, else the
// largest of the output's own sizes (in r_mode's list, which holds every output's, not a size only another monitor
// has) (B0130: the original's default is the first, smallest mode, usually 800 x 600)
static int R_NativeModeIndex(unsigned int output, const int (*modes)[2], int modeCount)
{
	uint32_t width = 0, height = 0;
	int index = -1;
	if (s_outputMonitor[output] && Sys_MonitorNativeSize(s_outputMonitor[output], &width, &height))
		index = R_FindMode(modes, modeCount, static_cast<int>(width), static_cast<int>(height));
	if (index < 0)
		index = R_FindMode(modes, modeCount, s_outputDesktop[output][0], s_outputDesktop[output][1]);
	if (index >= 0)
		return index;
	long long largest = -1;
	for (unsigned int i = 0; i < DX(displayModeCount)[output]; ++i)
	{
		const DXGI_MODE_DESC &mode = DX(displayModes)[output][i];
		const int listed = R_FindMode(modes, modeCount, static_cast<int>(mode.Width), static_cast<int>(mode.Height));
		const long long area = 1ll * mode.Width * mode.Height;
		if (listed >= 0 && area > largest)
		{
			largest = area;
			index = listed;
		}
	}
	return index < 0 ? 0 : index;
}

// The game's output: r_monitor's (1 the first output), else the one showing the game's window, else (before there is
// a window) the one showing Windows' primary monitor, else the first
static unsigned int R_GameOutput()
{
	const int chosen = r_monitor ? Dvar_GetInt(r_monitor) : 0;
	if (chosen > 0 && static_cast<unsigned int>(chosen) <= DX(monitorCount))
		return static_cast<unsigned int>(chosen - 1);
	const HWND window = DX(windows)[0].hwnd;
	const HMONITOR primary = MonitorFromWindow(window, window ? MONITOR_DEFAULTTONEAREST : MONITOR_DEFAULTTOPRIMARY);
	for (unsigned int i = 0; i < DX(monitorCount); ++i)
		if (s_outputMonitor[i] == primary)
			return i;
	return 0;
}

// P0034 (B0131): the refresh rate exclusive fullscreen asks for, and the settings the menu's Refresh Rate row shows
// (enhanced/lui/lui_cod_fileio.cpp), as the Vulkan renderer's (P0028), from DXGI's own mode lists:
// - r_refreshRate (archived): the rate to ask for, in Hz; 0, the default, is the highest the game's monitor lists at
//   the resolution. A rate it doesn't list there is taken as 0.
// - r_refreshRates (written here): those rates, highest first, as "240 144 60".
// - r_displayRefreshRate (written here): the rate the game's monitor runs at, after every mode change.
// A rate is the ratio DXGI lists (60000/1001 for 59.94 Hz); the settings name it in whole Hz, and of the rates that
// round to the same number the highest is the one asked for.
static const dvar_t *r_refreshRate;
static const dvar_t *r_refreshRates;
static const dvar_t *r_displayRefreshRate;
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);  // 14046CA30, no description

static void R_RegisterRefreshRateDvars()
{
	if (r_refreshRate != nullptr)
		return;
	r_refreshRate = _Dvar_RegisterInt("r_refreshRate", 0, 0, 10000, DVAR_ARCHIVE,
		"Exclusive fullscreen's refresh rate in Hz; 0 is the highest the monitor lists at the resolution");
	r_refreshRates = _Dvar_RegisterString("r_refreshRates", "", 0);
	r_displayRefreshRate = _Dvar_RegisterInt("r_displayRefreshRate", 0, 0, 10000, 0,
		"The refresh rate the game's monitor is running at (Hz)");
}

static unsigned int R_RateHz(const DXGI_RATIONAL &rate)
{
	return rate.Denominator ? (rate.Numerator + rate.Denominator / 2) / rate.Denominator : 0;
}

static bool R_RateAbove(const DXGI_RATIONAL &a, const DXGI_RATIONAL &b)
{
	return 1ull * a.Numerator * b.Denominator > 1ull * b.Numerator * a.Denominator;
}

// The progressive rates `output` lists at `width` x `height`, one per whole Hz (the highest of those that round to it),
// highest first, at most `capacity`. Returns the count.
static unsigned int R_OutputRates(unsigned int output, UINT width, UINT height, DXGI_RATIONAL *rates, unsigned int capacity)
{
	unsigned int count = 0;
	for (unsigned int i = 0; output < 8 && i < DX(displayModeCount)[output]; ++i)
	{
		const DXGI_MODE_DESC &mode = DX(displayModes)[output][i];
		if (mode.Width != width || mode.Height != height || mode.RefreshRate.Denominator == 0 || mode.RefreshRate.Numerator == 0)
			continue;
		if (mode.ScanlineOrdering == 2 || mode.ScanlineOrdering == 3)  // DXGI_MODE_SCANLINE_ORDER_UPPER/LOWER_FIELD_FIRST
			continue;
		unsigned int j = 0;
		while (j < count && R_RateHz(rates[j]) != R_RateHz(mode.RefreshRate))
			++j;
		if (j < count)
		{
			if (R_RateAbove(mode.RefreshRate, rates[j]))
				rates[j] = mode.RefreshRate;
		}
		else if (count < capacity)
			rates[count++] = mode.RefreshRate;
	}
	for (unsigned int i = 1; i < count; ++i)  // highest first
		for (unsigned int j = i; j > 0 && R_RateAbove(rates[j], rates[j - 1]); --j)
		{
			const DXGI_RATIONAL t = rates[j];
			rates[j] = rates[j - 1];
			rates[j - 1] = t;
		}
	return count;
}

// The rate exclusive fullscreen asks the game's monitor for at `width` x `height`: r_refreshRate's when listed there,
// else the highest listed there; 0/0 (DXGI's choice, as the original) when it lists none
static DXGI_RATIONAL R_FullscreenRefreshRate(UINT width, UINT height)
{
	DXGI_RATIONAL rates[64];
	const unsigned int count = R_OutputRates(R_GameOutput(), width, height, rates, 64);
	if (count == 0)
	{
		const DXGI_RATIONAL none = {0, 0};
		return none;
	}
	const int wanted = r_refreshRate != nullptr ? Dvar_GetInt(r_refreshRate) : 0;
	for (unsigned int i = 0; i < count; ++i)
		if (wanted > 0 && R_RateHz(rates[i]) == static_cast<unsigned int>(wanted))
			return rates[i];
	return rates[0];
}

// r_refreshRates: the rates at r_mode's size on the game's monitor
static void R_UpdateRefreshRateList()
{
	if (r_refreshRates == nullptr || r_mode == nullptr)
		return;
	char text[64 * 6] = "";
	const int mode = Dvar_GetInt(r_mode);
	const char *name = mode >= 0 ? DX(resolutionNameTable)[mode] : nullptr;  // "%ix%i"
	const char *x = name != nullptr ? strchr(name, 'x') : nullptr;
	if (x != nullptr && atoi(name) > 0 && atoi(x + 1) > 0)
	{
		DXGI_RATIONAL rates[64];
		const unsigned int count = R_OutputRates(R_GameOutput(), static_cast<UINT>(atoi(name)), static_cast<UINT>(atoi(x + 1)),
		                                         rates, 64);
		char *at = text;
		for (unsigned int i = 0; i < count; ++i)
			at += sprintf(at, i == 0 ? "%u" : " %u", R_RateHz(rates[i]));
	}
	DvarValue value;
	value.string = text;
	Dvar_SetVariant(const_cast<dvar_t *>(r_refreshRates), value, DVAR_SOURCE_INTERNAL);
}

// r_displayRefreshRate: the rate the game's monitor runs at
static void R_UpdateDisplayRefreshRate()
{
	const unsigned int output = R_GameOutput();
	if (r_displayRefreshRate != nullptr && output < 8 && s_outputMonitor[output] != nullptr)
		Dvar_SetIntFromSource(r_displayRefreshRate, static_cast<int>(Sys_MonitorRefreshRate(s_outputMonitor[output])),
		                      DVAR_SOURCE_INTERNAL);
}

// An output's display modes into dx.displayModes[monitor], as the original's, with the mode buffer freed (B0127).
static void R_ListOutputModes(IDXGIOutput *output, unsigned int monitor)
{
	UINT modeCount = 512;
	DXGI_MODE_DESC *modes = new DXGI_MODE_DESC[512];
	DX(displayModeCount)[monitor] = 0;
	HRESULT hr = IDXGIOutput_GetDisplayModeList(output, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_ENUM_MODES_SCALING,
	                                            &modeCount, modes);
	if (hr == DXGI_ERROR_NOT_CURRENTLY_AVAILABLE)
	{
		DEVMODEA devMode;
		if (GetSystemMetrics(SM_REMOTESESSION))
		{
			devMode.dmSize = sizeof(devMode);
			if (EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &devMode))
			{
				hr = 0;  // S_OK
				modeCount = 1;
				modes[0].Width = devMode.dmPelsWidth;
				modes[0].Height = devMode.dmPelsHeight;
				modes[0].Format = DXGI_FORMAT_R8G8B8A8_UNORM;
				modes[0].RefreshRate.Numerator = 60;
				modes[0].RefreshRate.Denominator = 1;
				modes[0].ScanlineOrdering = 1;  // progressive
				modes[0].Scaling = 1;           // centered
			}
		}
	}
	else if (hr == DXGI_ERROR_MORE_DATA)
	{
		hr = IDXGIOutput_GetDisplayModeList(output, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_ENUM_MODES_SCALING, &modeCount,
		                                    nullptr);
		if (hr >= 0)
		{
			delete[] modes;
			modes = new DXGI_MODE_DESC[modeCount];
			hr = IDXGIOutput_GetDisplayModeList(output, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_ENUM_MODES_SCALING,
			                                    &modeCount, modes);
		}
	}
	if (hr >= 0)
	{
		if (modeCount > 512)
		{
			// B0129: the original kept the first 512 in DXGI's order (smallest sizes first, each rate and scaling) and lost
			// the largest sizes, the native one too; here every size's highest rates first (enhanced/display_mode_select.h)
			qsort(modes, modeCount, sizeof(DXGI_MODE_DESC), R_CompareModesByRate);
			modeCount = DisplayModes_TakeBySize(modes, modeCount, DX(displayModes)[monitor], 512u,
			                                    [](const DXGI_MODE_DESC &a, const DXGI_MODE_DESC &b) {
				                                    return a.Width == b.Width && a.Height == b.Height;
			                                    });
			DX(displayModeCount)[monitor] = modeCount;
		}
		else
		{
			for (UINT i = 0; i < modeCount; ++i)
				DX(displayModes)[monitor][i] = modes[i];
			DX(displayModeCount)[monitor] = modeCount;
		}
	}
	delete[] modes;
}

// src: Store MP 14071F5A0, ZM 14071D150 R_PreCreateWindow. Enhanced (P0031):
// - B0128: without a DXGI factory it's the renderer's fatal error, saying so in the console, instead of returning with
//   r_mode never registered (the original's next read of r_mode faulted);
// - B0126: r_mode lists at most 512 sizes, the room its table has: further sizes from the later outputs are left out
//   (each output's own r_mode%i still lists all of its sizes, at most 512 as its modes are);
// - B0127: each output's mode buffer is freed, and so are the device and context of an NVIDIA adapter NVAPI turns down;
//   the device kept for the chosen adapter is the one R_CreateDeviceInternal renders with (no second device).
// Everything else is the original's, in the same order.
void R_PreCreateWindow()
{
	// B0132 (P0034): per-monitor DPI aware before the game's window is made, so sizes are the display's real pixels, as
	// the Vulkan renderer does (P0029). The exe declares no DPI awareness, so on a scaled display (a 2880x1620 laptop at
	// 150%) Windows told it the desktop was 1920x1080, sized its window in those units and stretched what it drew.
	static bool dpiAware;
	if (!dpiAware)
	{
		dpiAware = true;
		SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	}
	R_RegisterRefreshRateDvars();
	DX(adapterFullscreenWidth) = GetSystemMetrics(SM_CXSCREEN);
	DX(adapterFullscreenHeight) = GetSystemMetrics(SM_CYSCREEN);
	IDXGIFactory1 *factory;
	if (CreateDXGIFactory1(&IID_IDXGIFactory1, reinterpret_cast<void **>(&factory)) < 0)
		R_DisplayModeFatal("DXGI is unavailable: no display adapter or mode can be listed");
	memset(s_outputMonitor, 0, sizeof(s_outputMonitor));
	memset(s_outputDesktop, 0, sizeof(s_outputDesktop));
	IDXGIAdapter1 *adapter;
	for (int adapterIndex = 0; IDXGIFactory1_EnumAdapters1(factory, adapterIndex, &adapter) >= 0; ++adapterIndex)
	{
		DXGI_ADAPTER_DESC adapterDesc;
		IDXGIAdapter_GetDesc(adapter, &adapterDesc);
		ID3D11Device *device;
		ID3D11DeviceContext *context;
		D3D_FEATURE_LEVEL featureLevel;
		bool byNvAPI = false;
		if (adapterDesc.VendorId == 0x10DE)
		{
			if (!DX(nvInitialized))
				DX(nvInitialized) = NvAPI_Initialize() == 0;
			int supportedLevel;
			if (NvAPI_D3D11_CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, s_featureLevels, 3,
			                             D3D11_SDK_VERSION, &device, &featureLevel, &context, &supportedLevel) != 0)
			{
				IUnknown_Release(adapter);
				continue;
			}
			if (supportedLevel < 1)
			{
				IUnknown_Release(device);  // B0127: the original kept them
				IUnknown_Release(context);
				IUnknown_Release(adapter);
				continue;
			}
			byNvAPI = !r_nvapiDeviceFallback;
		}
		else if (D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, s_featureLevels, 3,
		                           D3D11_SDK_VERSION, &device, &featureLevel, &context) < 0)
		{
			IUnknown_Release(adapter);
			continue;
		}
		if (featureLevel < D3D_FEATURE_LEVEL_10_0)
		{
			IUnknown_Release(device);
			IUnknown_Release(context);
			IUnknown_Release(adapter);
			continue;
		}
		for (DX(monitorCount) = 0; DX(monitorCount) < 8; ++DX(monitorCount))
		{
			IDXGIOutput *output = nullptr;
			if (IDXGIAdapter_EnumOutputs(adapter, DX(monitorCount), &output) < 0)
				break;
			DXGI_OUTPUT_DESC outputDesc;
			IDXGIOutput_GetDesc(output, &outputDesc);
			s_outputMonitor[DX(monitorCount)] = outputDesc.Monitor;
			s_outputDesktop[DX(monitorCount)][0] = outputDesc.DesktopCoordinates.right - outputDesc.DesktopCoordinates.left;
			s_outputDesktop[DX(monitorCount)][1] = outputDesc.DesktopCoordinates.bottom - outputDesc.DesktopCoordinates.top;
			R_ListOutputModes(output, DX(monitorCount));
			IUnknown_Release(output);
		}
		IUnknown_Release(adapter);
		if (DX(monitorCount) != 0)
		{
			DX(vendorId) = adapterDesc.VendorId;
			DX(device) = device;
			DX(context) = context;
			DX(adapterIndex) = adapterIndex;
			s_deviceByNvAPI = byNvAPI;
			s_deviceSetUp = false;
			break;
		}
		IUnknown_Release(device);
		IUnknown_Release(context);
	}
	IUnknown_Release(factory);

	// r_mode: the unique sizes of every output
	int modes[R_MODE_LIST_MAX][2];
	int modeCount = 0;
	int dropped = 0;
	for (unsigned int monitor = 0; monitor < DX(monitorCount); ++monitor)
	{
		qsort(DX(displayModes)[monitor], DX(displayModeCount)[monitor], sizeof(DXGI_MODE_DESC), R_CompareModes);
		dropped += R_AddUniqueModes(monitor, modes, &modeCount);
	}
	if (dropped)
		R_DISPLAY_MODE_PRINT("^3r_mode lists the first %i display sizes; %i more on the other monitors are in their "
		                     "r_mode%%i\n", R_MODE_LIST_MAX, dropped);
	if (modeCount == 0)
		R_DisplayModeFatal("No valid resolutions of 800 x 600 or above found");
	char *text = DX(modeText);
	R_BuildModeNames(modes, modeCount, DX(resolutionNameTable), &text);
	// B0130: the game monitor's native size, not the first (smallest) size
	s_nativeMode = R_NativeModeIndex(R_GameOutput(), modes, modeCount);
	const dvar_t *existing = Dvar_FindMalleableVar("r_mode");
	r_mode = _Dvar_RegisterEnum("r_mode", DX(resolutionNameTable), s_nativeMode, 0x21);
	if (existing == nullptr)
		R_ValidateModeDvar(false);

	// r_mode1 ...: each output's own
	text = DX(monitorModeText);
	for (unsigned int monitor = 0; monitor < DX(monitorCount);)
	{
		if (DX(displayModeCount)[monitor] == 0)
			R_DisplayModeFatal("No valid resolutions of 800 x 600 or above found");
		int monitorModes = 0;
		R_AddUniqueModes(monitor, modes, &monitorModes);  // at most 512: the output's own modes
		if (monitorModes == 0)
			R_DisplayModeFatal("No valid resolutions of 800 x 600 or above found");
		R_BuildModeNames(modes, monitorModes, DX(monitorResolutionNameTable)[monitor], &text);
		const int defaultIndex = R_NativeModeIndex(monitor, modes, monitorModes);  // B0130
		++monitor;
		char dvarName[32];
		sprintf(dvarName, "r_mode%i", monitor);
		_Dvar_RegisterEnum(dvarName, DX(monitorResolutionNameTable)[monitor - 1], defaultIndex, 0x4000);
	}
	Dvar_SetIntFromSource(store_r_monitorCount, DX(monitorCount), DVAR_SOURCE_INTERNAL);
	R_UpdateRefreshRateList();  // P0034
}

// src: Store MP 14071F490 R_ValidateModeDvar (name made up). Enhanced (B0130): r_mode from r_defaultMode when that names
// a listed mode, as the original's; otherwise the game monitor's native size (R_PreCreateWindow's s_nativeMode), where
// the original asks for the desktop's size and, when that isn't listed, leaves r_mode at its first, smallest mode.
// The Vulkan renderer's is the same (enhanced/gfx_vk/r_init.cpp).
void R_ValidateModeDvar(bool external)
{
	const char *defStr = "";
	if (r_defaultMode != nullptr)
	{
		if (r_defaultMode->type == DVAR_TYPE_ENUM)
		{
			if (r_defaultMode->domain.enumeration.stringCount != 0)
				defStr = r_defaultMode->domain.enumeration.strings[r_defaultMode->current.integer];
		}
		else
			defStr = r_defaultMode->current.string;
	}
	const DvarSetSource source = external ? DVAR_SOURCE_EXTERNAL : DVAR_SOURCE_INTERNAL;
	int count = 0;
	for (; DX(resolutionNameTable)[count] != nullptr; ++count)
		if (strcmp(defStr, DX(resolutionNameTable)[count]) == 0)
		{
			Dvar_SetIntFromSource(r_mode, count, source);
			return;
		}
	if (s_nativeMode >= 0 && s_nativeMode < count)
		Dvar_SetIntFromSource(r_mode, s_nativeMode, source);
}

void R_SetWndParms(GfxWindowParms *wndParms);
void R_UpdateWindowStyle(const GfxWindowParms *wndParms);
void R_StoreWindowSettings(const GfxWindowParms *wndParms);
void R_SetDefaultModeDvar();
extern const dvar_t *r_fullscreen;
extern const dvar_t *r_aaSamples;
extern const dvar_t *r_previousFullscreen;  // MP 1427E7280, ZM 1427E5300

// r_fullscreen's value, 0 without the dvar (as the faithful file's)
static int R_FullscreenMode()
{
	return r_fullscreen != nullptr ? Dvar_GetInt(r_fullscreen) : 0;
}

// Out of exclusive fullscreen, and the window's frame put back (as the faithful file's R_LeaveFullscreen)
static void R_LeaveFullscreen()
{
	GfxWindowParms wndParms;
	DX(ignoreResize) = true;
	R_SetWndParms(&wndParms);
	wndParms.hwnd = DX(windows)[0].hwnd;
	IDXGISwapChain_SetFullscreenState(DX(swapChain), FALSE, nullptr);  // whether it took: R_MatchDvarsToDisplay (P0042)
	R_UpdateWindowStyle(&wndParms);
	DX(ignoreResize) = false;
}

// P0042 (B0060): after a video restart, the dvars put back to what the display did when a change didn't take. A
// switch into exclusive fullscreen that DXGI refused (the window not in front, the output taken) leaves the swap
// chain windowed; a switch out that failed leaves it fullscreen; a mode ResizeTarget refused leaves the old size. The
// original left r_fullscreen and r_mode holding the new values and the window styled for them.
static void R_MatchDvarsToDisplay(const DvarValue &oldFullscreen, int oldFullscreenMode, bool fullscreenChanged,
                                  const DvarValue &oldMode, bool modeRefused)
{
	bool restyle = false;
	BOOL inFullscreen = FALSE;
	if (fullscreenChanged && IDXGISwapChain_GetFullscreenState(DX(swapChain), &inFullscreen, nullptr) >= 0
	    && (R_FullscreenMode() == 1) != (inFullscreen != FALSE))
	{
		// the mode the display is in: exclusive if the swap chain still is, else the one before (windowed when that
		// was exclusive too); the old value itself when it is that mode, whatever the dvar's type
		const int now = inFullscreen ? 1 : oldFullscreenMode == 1 ? 0 : oldFullscreenMode;
		if (now == oldFullscreenMode)
			Dvar_SetVariant(const_cast<dvar_t *>(r_fullscreen), oldFullscreen, DVAR_SOURCE_INTERNAL);
		else
			Dvar_SetIntFromSource(r_fullscreen, now, DVAR_SOURCE_INTERNAL);
		restyle = true;
	}
	if (modeRefused)
	{
		Dvar_SetVariant(const_cast<dvar_t *>(r_mode), oldMode, DVAR_SOURCE_INTERNAL);
		restyle = true;
	}
	if (!restyle)
		return;
	GfxWindowParms wndParms;
	R_SetWndParms(&wndParms);
	wndParms.hwnd = DX(windows)[0].hwnd;
	R_UpdateWindowStyle(&wndParms);
	DX(needResizeBuffers) = true;
}

// src: Store MP 140721060 R_CheckAndApplyVidRestart (name made up). Enhanced (P0034, B0131): after the switch into
// exclusive fullscreen the target is resized at the chosen refresh rate (R_SetupSwapChainDesc's, R_FullscreenRefreshRate)
// where the original zeroed it and left DXGI to choose; leaving fullscreen still passes 0/0 (a window runs at the
// desktop's rate). r_displayRefreshRate and r_refreshRates follow each change. Its quirks are kept (B0061, B0062).
void R_CheckAndApplyVidRestart()
{
	if (!DX(vidRestart))
		return;
	bool fullscreenChanged = false, modeChanged = false, aaChanged = false, monitorChanged;
	const DvarValue oldFullscreen = r_fullscreen->current;  // P0042: what the display has now
	const int oldFullscreenMode = R_FullscreenMode();
	const DvarValue oldMode = r_mode->current;
	bool modeRefused = false;
	if (!Dvar_ValuesEqual(static_cast<dvarType_t>(r_fullscreen->type), r_fullscreen->current, r_fullscreen->latched))
	{
		if (R_FullscreenMode() != 0)
			Dvar_SetIntFromSource(r_previousFullscreen, R_FullscreenMode(), DVAR_SOURCE_INTERNAL);
		Dvar_SetVariant(const_cast<dvar_t *>(r_fullscreen), r_fullscreen->latched, DVAR_SOURCE_INTERNAL);
		fullscreenChanged = true;
		if (R_FullscreenMode() == 2)
		{
			// borderless: out of exclusive fullscreen first, and the mode becomes the monitor's own
			modeChanged = true;
			R_LeaveFullscreen();
			R_SetDefaultModeDvar();
		}
	}
	if (!Dvar_ValuesEqual(static_cast<dvarType_t>(r_aaSamples->type), r_aaSamples->current, r_aaSamples->latched))
	{
		Dvar_SetVariant(const_cast<dvar_t *>(r_aaSamples), r_aaSamples->latched, DVAR_SOURCE_INTERNAL);
		aaChanged = true;
	}
	if (!Dvar_ValuesEqual(static_cast<dvarType_t>(r_mode->type), r_mode->current, r_mode->latched))
	{
		Dvar_SetVariant(const_cast<dvar_t *>(r_mode), r_mode->latched, DVAR_SOURCE_INTERNAL);
		modeChanged = true;
	}
	GfxWindowParms wndParms;
	DXGI_SWAP_CHAIN_DESC swapChainDesc;
	if (!Dvar_ValuesEqual(static_cast<dvarType_t>(r_monitor->type), r_monitor->current, r_monitor->latched))
	{
		Dvar_SetVariant(const_cast<dvar_t *>(r_monitor), r_monitor->latched, DVAR_SOURCE_INTERNAL);
		monitorChanged = true;
		R_SetWndParms(&wndParms);
		wndParms.hwnd = DX(windows)[0].hwnd;
		R_SetupSwapChainDesc(&swapChainDesc, &wndParms);
		if (R_FullscreenMode() == 1)
		{
			// exclusive fullscreen moves to the other monitor: out, a second's wait (B0061), the window moved there, and
			// in again on r_monitor's output.
			R_LeaveFullscreen();
			Sleep(1000);
			// P0119 (B0062): whatever changed with it, the buffers are made again for the new monitor; the original left
			// that to the window's size message unless the antialiasing changed
			DX(needResizeBuffers) = true;
			R_UpdateWindowStyle(&wndParms);
			IDXGISwapChain_ResizeTarget(DX(swapChain), &swapChainDesc.BufferDesc);
			R_SetFullscreenOutput();
			IDXGISwapChain_ResizeTarget(DX(swapChain), &swapChainDesc.BufferDesc);
			// out and in again: whether it is back in, whatever r_fullscreen did
			R_MatchDvarsToDisplay(oldFullscreen, oldFullscreenMode, true, oldMode, false);
			R_UpdateDisplayRefreshRate();
			R_UpdateRefreshRateList();
			if (DX(resolutionCallback) != nullptr)
				DX(resolutionCallback)(false);
			DX(vidRestart) = false;
			return;
		}
	}
	else
	{
		R_SetWndParms(&wndParms);
		wndParms.hwnd = DX(windows)[0].hwnd;
		R_SetupSwapChainDesc(&swapChainDesc, &wndParms);
		monitorChanged = false;
	}
	if (aaChanged)
		DX(needResizeBuffers) = true;
	if (modeChanged)
		modeRefused = IDXGISwapChain_ResizeTarget(DX(swapChain), &swapChainDesc.BufferDesc) < 0;
	if (fullscreenChanged)
	{
		if (R_FullscreenMode() == 1)
		{
			R_SetFullscreenOutput();
		}
		else
		{
			R_LeaveFullscreen();
			DX(needResizeBuffers) = true;
		}
		R_UpdateWindowStyle(&wndParms);
		if (!modeChanged)
		{
			R_StoreWindowSettings(&wndParms);
			DX(needResizeBuffers) = true;
			if (DX(resolutionCallback) != nullptr)
				DX(resolutionCallback)(true);
		}
		// B0131: the chosen rate in exclusive fullscreen (the original zeroed it here, leaving the rate to DXGI); 0/0
		// in a window, whose rate is the desktop's
		if (R_FullscreenMode() != 1)
		{
			swapChainDesc.BufferDesc.RefreshRate.Numerator = 0;
			swapChainDesc.BufferDesc.RefreshRate.Denominator = 0;
		}
		IDXGISwapChain_ResizeTarget(DX(swapChain), &swapChainDesc.BufferDesc);
	}
	else if (monitorChanged)
	{
		R_UpdateWindowStyle(&wndParms);
	}
	R_MatchDvarsToDisplay(oldFullscreen, oldFullscreenMode, fullscreenChanged, oldMode, modeRefused);
	R_UpdateDisplayRefreshRate();
	R_UpdateRefreshRateList();
	if (DX(resolutionCallback) != nullptr)
		DX(resolutionCallback)(false);
	DX(vidRestart) = false;
}
#endif  // !T6_EXPLICIT
#endif
