// enhanced/gfx_vk/r_init.cpp: gfx_d3d/r_init.cpp's device creation for the Vulkan renderer. R_CreateDeviceInternal makes
// the renderer (vk_renderer.h) for the game's window instead of the Direct3D device, context and swap chain;
// R_InitHardware puts the renderer's worker contexts where the Direct3D build keeps its deferred contexts;
// R_SetFullscreenOutput takes the display for exclusive fullscreen. The faithful versions are in src/gfx_d3d/r_init.cpp
// and r_init_store.cpp; the bookkeeping they do on the engine's own state is kept here.
#define T6_SOURCE "gfx_d3d/r_init.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/gfx_vk/vk_renderer.h"
#include "enhanced/gfx_vk/vk_win32.h"
#undef Com_sprintf

extern const dvar_t *r_shaderWarming;
extern const dvar_t *r_vsync;
void R_SetDefaultModeDvar();
void R_SetupSwapChainDesc(DXGI_SWAP_CHAIN_DESC *swapChainDesc, const GfxWindowParms *wndParms);
void R_InitCmdBufState(GfxCmdBufState *state, const GfxBackEndData *data);
void R_UpdateWindowStyle(const GfxWindowParms *wndParms);
void store_140215300();
void store_140217160();
void R_InitScene();
void store_14071E6E0();
bool R_CreateForInitOrReset();
void R_StoreWindowSettings(const GfxWindowParms *wndParms);
void R_SetRenderTarget(const StoreCmdBufContext *context, unsigned char target);
extern GfxWindowParms store_wndParms;
extern float store_gammaBrightness;
extern bool s_gammaNeedUpdate;
extern const dvar_t *store_r_resolution;
extern const dvar_t *store_r_fontResolution;
extern const dvar_t *store_r_multiGpu;

namespace {

const size_t SHADER_ARENA_SIZE = 16u << 20;
// a deferred context's first constant ring; it grows when a worker's pass needs more
const VkDeviceSize DEFERRED_RING_SIZE = 64u << 10;

void Report(const char *text)
{
	Com_Printf(8, "^1%s\n", text);  // the Store exe compiled Com_PrintError out; Com_Printf is enhanced/client/cl_console.cpp's
}

// The monitors in the order Windows enumerates them. r_monitor counts the adapter's DXGI outputs in the Direct3D
// build; the two orders agree on the machines checked so far only by assumption (docs/vulkan-renderer.md, "Open").
struct MonitorList
{
	HMONITOR monitors[16];
	int count;
};

BOOL WINAPI CollectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM data)
{
	MonitorList *list = reinterpret_cast<MonitorList *>(data);
	if (list->count < 16)
		list->monitors[list->count++] = monitor;
	return TRUE;
}

// r_monitor's monitor (1 for the first), or the one holding the window for 0 or a number past the last; `index` is set
// to the monitor's number in the list (r_currentMonitor).
HMONITOR MonitorFor(int monitorIndex, HWND window, int *index)
{
	MonitorList list = {};
	EnumDisplayMonitors(nullptr, nullptr, CollectMonitor, reinterpret_cast<LPARAM>(&list));
	if (monitorIndex >= 1 && monitorIndex <= list.count)
	{
		*index = monitorIndex;
		return list.monitors[monitorIndex - 1];
	}
	const HMONITOR containing = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
	*index = 0;
	for (int i = 0; i < list.count; ++i)
		if (list.monitors[i] == containing)
			*index = i + 1;
	return containing;
}

gfxvk::Win32FullScreenRequest s_fullScreenRequest;

}  // namespace

// 14071FEA0 (Store only; name made up), Vulkan: the renderer for `hwnd`, its swapchain at the description's size.
// Exclusive fullscreen is requested on r_monitor's monitor when wndParms asks for it, taken by R_SetFullscreenOutput,
// and the window minimized when it could not be had, as the Direct3D build does. The four constant buffers are not
// made: each command context's constant ring holds the constants (vk_context.h). Returns 0, or -1 when the machine
// can't run the renderer (it has said why).
HRESULT R_CreateDeviceInternal(HWND hwnd, int, DXGI_SWAP_CHAIN_DESC *swapChainDesc, const GfxWindowParms *wndParms)
{
	swapChainDesc->OutputWindow = hwnd;
	// registered as the Direct3D build does, but off by default: the Vulkan renderer compiles every pipeline at load,
	// so there is nothing to warm (the Direct3D build turns it on for AMD's driver)
	r_shaderWarming = _Dvar_RegisterBool("r_shaderWarming", false, 0, "");
	DX(needsShaderWarming) = Dvar_GetBool(r_shaderWarming);
	DX(adapterFullscreenWidth) = GetSystemMetrics(SM_CXSCREEN);
	DX(adapterFullscreenHeight) = GetSystemMetrics(SM_CYSCREEN);
	if (gfxvk::g_renderer == nullptr)
	{
		void *memory = VirtualAlloc(nullptr, sizeof(gfxvk::Renderer) + SHADER_ARENA_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		if (memory == nullptr)
		{
			Report("Vulkan: no memory for the renderer");
			return -1;
		}
		gfxvk::Renderer *renderer = static_cast<gfxvk::Renderer *>(memory);
		static gfxvk::Host host;
		if (!gfxvk::Win32_InitHost(&host, hwnd, Report))
			return -1;
		int monitorIndex = 0;
		const HMONITOR monitor = MonitorFor(Dvar_GetInt(r_monitor), hwnd, &monitorIndex);
		gfxvk::RendererDesc desc = {};
		desc.host = &host;
		desc.swapchain.width = swapChainDesc->BufferDesc.Width;
		desc.swapchain.height = swapChainDesc->BufferDesc.Height;
		desc.swapchain.vsync = Dvar_GetBool(r_vsync);
		desc.swapchain.next = gfxvk::Win32_FullScreenRequest(&s_fullScreenRequest, monitor, wndParms->fullscreen);
		desc.msaaSamples = DX(multiSampleType);
		desc.shaderArena = static_cast<unsigned char *>(memory) + sizeof(gfxvk::Renderer);
		desc.shaderArenaSize = SHADER_ARENA_SIZE;
		desc.deferredContexts = gfxvk::RENDERER_DEFERRED_CONTEXTS;
		desc.deferredRingSize = DEFERRED_RING_SIZE;
		if (!gfxvk::CreateRenderer(renderer, &desc))
		{
			VirtualFree(memory, 0, MEM_RELEASE);
			return -1;
		}
		gfxvk::g_renderer = renderer;
	}
	// the render thread's context where the Direct3D build keeps the immediate context. DX(device) and DX(swapChain)
	// stay null: what still calls them is replaced in the steps that follow (docs/vulkan-renderer.md)
	DX(context) = reinterpret_cast<ID3D11DeviceContext *>(&gfxvk::g_renderer->immediate);
	// the native resolution: the monitor the window is on
	MONITORINFO monitorInfo;
	monitorInfo.cbSize = sizeof(monitorInfo);
	if (GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitorInfo))
	{
		DX(adapterNativeWidth) = monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left;
		DX(adapterNativeHeight) = monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top;
		DX(adapterNativeIsValid) = true;
	}
	else
	{
		DX(adapterNativeWidth) = GetSystemMetrics(SM_CXSCREEN);
		DX(adapterNativeHeight) = GetSystemMetrics(SM_CYSCREEN);
		DX(adapterNativeIsValid) = DX(adapterNativeWidth) > 0 && DX(adapterNativeHeight) > 0;
	}
	if (wndParms->fullscreen)
	{
		R_SetFullscreenOutput();
		if (!gfxvk::g_renderer->device.exclusiveHeld)
		{
			Report("Vulkan: exclusive fullscreen could not be had on this display (VK_EXT_full_screen_exclusive)");
			ShowWindow(wndParms->hwnd, SW_MINIMIZE);
		}
	}
	return 0;
}

// 140720E00 (name made up), Vulkan: takes the display for the swapchain made with the fullscreen request, and records
// the monitor in r_currentMonitor. The gamma ramp the Direct3D build sets on the output afterwards (RB_SetGammaRamp)
// becomes a present-time curve in the Vulkan renderer and is not set here.
void R_SetFullscreenOutput()
{
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	if (renderer == nullptr)
		return;
	int monitorIndex = 0;
	MonitorFor(Dvar_GetInt(r_monitor), static_cast<HWND>(renderer->device.host.window), &monitorIndex);
	gfxvk::AcquireFullScreenExclusive(&renderer->device);
	Dvar_SetIntFromSource(r_currentMonitor, monitorIndex, DVAR_SOURCE_INTERNAL);
}

// 1407203B0, Vulkan: as the faithful R_InitHardware, with the renderer's worker contexts in dx.cmdBuf where the
// Direct3D build creates its deferred contexts, and the render thread's context as the main command-buffer state's
// device. Primitive topology is pipeline state, so nothing is set for it.
bool R_InitHardware(const GfxWindowParms *wndParms)
{
	store_wndParms = *wndParms;
	const HWND hwnd = wndParms->hwnd;
	store_depthTextureFormat = 0x14;  // DXGI_FORMAT_D32_FLOAT_S8X24_UINT
	DXGI_SWAP_CHAIN_DESC swapChainDesc;
	R_SetupSwapChainDesc(&swapChainDesc, wndParms);
	if (R_CreateDeviceInternal(hwnd, 0, &swapChainDesc, wndParms) < 0)
		return false;
	gfxvk::Renderer *renderer = gfxvk::g_renderer;
	for (int type = 0; type < 4; ++type)
		for (int i = 0; i < 33; ++i)
			DX(cmdBuf)[type].context[i] = reinterpret_cast<ID3D11DeviceContext *>(&renderer->deferred[type * 33 + i]);
	if (r_fullscreen != nullptr && Dvar_GetInt(r_fullscreen) == 2)
	{
		R_SetDefaultModeDvar();
		R_UpdateWindowStyle(wndParms);
	}
	Dvar_SetIntFromSource(store_r_resolution, wndParms->displayHeight, DVAR_SOURCE_INTERNAL);
	Dvar_SetIntFromSource(store_r_fontResolution, 720, DVAR_SOURCE_INTERNAL);
	store_140215300();
	store_140217160();
	DX(gpuCount) = 1;
	if (store_r_multiGpu != nullptr)
		Dvar_GetBool(store_r_multiGpu);
	R_StoreWindowSettings(wndParms);
	gfxCmdBufSourceState.sceneViewport.width = vidConfig.displayWidth;
	gfxCmdBufSourceState.sceneViewport.height = vidConfig.displayHeight;
	gfxCmdBufSourceState.sceneViewport.x = 0;
	gfxCmdBufSourceState.sceneViewport.y = 0;
	if (!R_CreateForInitOrReset())
		return false;
	EnterCriticalSection(&s_criticalSectionDxDevice);
	memset(&gfxCmdBufInput, 0, sizeof(gfxCmdBufInput));
	R_InitCmdBufSourceState(&gfxCmdBufSourceState, &gfxCmdBufInput, 0);
	gfxCmdBufState.prim.device = DX(context);
	R_InitCmdBufState(&gfxCmdBufState, backEndData);
	gfxCmdBufSourceState.sceneViewport.width = vidConfig.displayWidth;
	gfxCmdBufSourceState.sceneViewport.height = vidConfig.displayHeight;
	gfxCmdBufSourceState.renderTargetWidth = store_renderTargets[2].width;
	gfxCmdBufSourceState.renderTargetHeight = store_renderTargets[2].height;
	gfxCmdBufSourceState.sceneViewport.x = 0;
	gfxCmdBufSourceState.sceneViewport.y = 0;
	gfxCmdBufSourceState.viewportBehavior = 1;
	StoreCmdBufContext context = gfxCmdBufContext;
	R_SetRenderTarget(&context, 2);
	LeaveCriticalSection(&s_criticalSectionDxDevice);
	if (store_gammaBrightness != 0.9f)
	{
		Dvar_SetFloatFromSource(r_brightness, 0.9f, DVAR_SOURCE_INTERNAL);
		store_gammaBrightness = 0.9f;
		s_gammaNeedUpdate = true;
	}
	R_InitScene();
	store_14071E6E0();
	DX(windows)[DX(windowCount)].hwnd = wndParms->hwnd;
	DX(windows)[DX(windowCount)].width = wndParms->displayWidth;
	DX(windows)[DX(windowCount)].height = wndParms->displayHeight;
	++DX(windowCount);
	return true;
}
#endif
