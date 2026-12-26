// enhanced/gfx_vk/r_init.cpp: gfx_d3d/r_init.cpp's device creation for the Vulkan renderer. R_CreateDeviceInternal makes
// the renderer (vk_renderer.h) for the game's window instead of the Direct3D device, context and swap chain;
// R_InitHardware puts the renderer's worker contexts where the Direct3D build keeps its deferred contexts;
// R_SetFullscreenOutput takes the display for exclusive fullscreen. The faithful versions are in src/gfx_d3d/r_init.cpp
// and r_init_store.cpp; the bookkeeping they do on the engine's own state is kept here.
#define T6_SOURCE "gfx_d3d/r_init.cpp"
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#include "gfx_d3d/r_store_local.h"
#include "enhanced/enhanced_files.h"
#include "enhanced/hdr.h"
#include "enhanced/gfx_vk/vk_renderer.h"
#include "enhanced/gfx_vk/vk_win32.h"
#include "enhanced/gfx_vk/r_latency.h"
#include <stdio.h>
#include <stdlib.h>
#undef Com_sprintf

extern const dvar_t *r_shaderWarming;
const dvar_t *r_vkModelInstancing;
extern const dvar_t *r_vsync;
void R_SetDefaultModeDvar();
void R_InitCmdBufState(GfxCmdBufState *state, const GfxBackEndData *data);
void R_UpdateWindowStyle(const GfxWindowParms *wndParms);
void store_140215300();
void store_140217160();
void R_InitScene();
void store_14071E6E0();
bool R_CreateForInitOrReset();
void R_StoreWindowSettings(const GfxWindowParms *wndParms);
void R_SetRenderTarget(const StoreCmdBufContext *context, unsigned char target);
void RB_SetGammaRamp();
bool Sys_IsRenderThread();
void R_VkApplyFullscreenRequest();
extern GfxWindowParms store_wndParms;
extern float store_gammaBrightness;
extern bool s_gammaNeedUpdate;
extern const dvar_t *store_r_resolution;
extern const dvar_t *store_r_fontResolution;
extern const dvar_t *store_r_multiGpu;
extern "C" const dvar_t *store_r_monitorCount;  // 1427E7008
const dvar_t *_Dvar_RegisterEnum(const char *dvarName, const char **valueList, int defaultIndex, unsigned int flags);
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);  // 14046CA30, no description
extern "C" int vsnprintf(char *buffer, size_t bufferCount, const char *format, va_list args);  // enhanced/universal/crt_store.cpp
void R_ValidateModeDvar(bool external);
[[noreturn]] void R_FatalInitError();  // 14071E350 (its message parameter dropped: src/gfx_d3d/r_init_store.cpp)

namespace {

const size_t SHADER_ARENA_SIZE = 16u << 20;
// a deferred context's first constant ring; it grows when a worker's pass needs more
const gfx::DeviceSize DEFERRED_RING_SIZE = 64u << 10;

// t6_vulkan.log next to t6_enhanced.dll: what the renderer found and did at start-up and on every mode change, and why
// it failed. Written from the first line on (made anew each run), so it is there even when the game stops with its
// "DirectX encountered an unrecoverable error" box before the console can be seen.
HANDLE s_log = nullptr;  // INVALID_HANDLE_VALUE once making the file failed

void LogLine(const char *text)
{
	if (s_log == nullptr)
	{
		wchar_t path[600];
		DWORD n = GetModuleFileNameW(GetModuleHandleW(T6_ENHANCED_DLL), path, 520);
		if (n == 0 || n >= 520)
		{
			s_log = INVALID_HANDLE_VALUE;
			return;
		}
		while (n != 0 && path[n - 1] != L'\\' && path[n - 1] != L'/')
			--n;
		const wchar_t *name = T6_RENDERER_LOG;
		for (int i = 0; name[i] != 0; ++i)
			path[n++] = name[i];
		path[n] = 0;
		s_log = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	}
	if (s_log == INVALID_HANDLE_VALUE)
		return;
	char line[600];
	int length = sprintf(line, "%8lu ", static_cast<unsigned long>(GetTickCount()));
	for (size_t i = 0; text[i] != 0 && length < static_cast<int>(sizeof(line)) - 3; ++i)
		line[length++] = text[i];
	line[length++] = '\r';
	line[length++] = '\n';
	DWORD written = 0;
	WriteFile(s_log, line, static_cast<DWORD>(length), &written, nullptr);
}

void Log(const char *format, ...)
{
	char text[512];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof(text), format, args);  // enhanced/universal/crt_store.cpp's
	va_end(args);
	LogLine(text);
}

void Report(const char *text)
{
	LogLine(text);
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

gfx::Win32FullScreenRequest s_fullScreenRequest;
gfx::Win32FullScreenRequest s_borderlessRequest;  // what an exclusive swapchain the driver refuses is made with instead

// The unique sizes of 800 x 600 or more among an output's modes, added to the list; at most `capacity` (the faithful
// function has no bound, B0126)
void AddUniqueModes(unsigned int monitor, int (*modes)[2], int *modeCount, int capacity)
{
	for (unsigned int i = 0; i < DX(displayModeCount)[monitor] && *modeCount < capacity; ++i)
	{
		const int width = static_cast<int>(DX(displayModes)[monitor][i].Width);
		const int height = static_cast<int>(DX(displayModes)[monitor][i].Height);
		int j = 0;
		while (j < *modeCount && !(modes[j][0] == width && modes[j][1] == height))
			++j;
		if (j == *modeCount && width >= 800 && height >= 600)
		{
			modes[*modeCount][0] = width;
			modes[*modeCount][1] = height;
			++*modeCount;
		}
	}
}

// r_mode's strings for a list of unique modes, as the faithful function makes them: "%ix%i" each at *text (moved past
// them), a null after the last; the default is the first (the faithful choice: the first mode while it is under
// 640 x 480, which no listed mode is)
int BuildModeNames(const int (*modes)[2], int modeCount, const char **names, char **text)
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

[[noreturn]] void NoValidResolutions()
{
	va("No valid resolutions of %i x %i or above found", 800, 600);
	R_FatalInitError();
}

// The enhanced build's refresh rate settings (B0131; the settings menu's Refresh Rate row, enhanced/lui/lui_cod_fileio.cpp):
// - r_refreshRate (archived, so t6_enhanced.cfg keeps it): the rate exclusive fullscreen asks for; 0, the default, is
//   the highest the monitor lists at the resolution. A rate the monitor doesn't list there is taken as 0.
// - r_refreshRates (written here): the rates the monitor lists at r_mode's resolution, highest first, as "500 240 144".
// - r_displayRefreshRate (written here): the rate the game's monitor is running at, after every mode change.
// A windowed or borderless game runs at the desktop's rate, which only Windows sets.
const dvar_t *r_refreshRate;
const dvar_t *r_refreshRates;
const dvar_t *r_displayRefreshRate;

void RegisterRefreshDvars()
{
	if (r_refreshRate != nullptr)
		return;
	r_refreshRate = _Dvar_RegisterInt("r_refreshRate", 0, 0, 10000, DVAR_ARCHIVE,
		"Exclusive fullscreen's refresh rate in Hz; 0 is the highest the monitor lists at the resolution");
	r_refreshRates = _Dvar_RegisterString("r_refreshRates", "", 0);
	r_displayRefreshRate = _Dvar_RegisterInt("r_displayRefreshRate", 0, 0, 10000, 0,
		"The refresh rate the game's monitor is running at (Hz)");
}

// The monitor r_monitor names, or the one holding the game's window (the primary one before there is a window)
HMONITOR GameMonitor()
{
	const HWND window = DX(windows)[0].hwnd;
	if (window == nullptr && (r_monitor == nullptr || Dvar_GetInt(r_monitor) == 0))
		return MonitorFromWindow(nullptr, MONITOR_DEFAULTTOPRIMARY);
	int index = 0;
	return MonitorFor(r_monitor != nullptr ? Dvar_GetInt(r_monitor) : 0, window, &index);
}

// The rate exclusive fullscreen asks `monitor` for at `width` x `height`: r_refreshRate when the monitor lists it at
// that size, otherwise the highest it lists there (0, the current rate, when it lists none)
uint32_t FullscreenRefreshRate(HMONITOR monitor, uint32_t width, uint32_t height)
{
	uint32_t rates[64];
	const uint32_t count = gfx::Win32_RefreshRates(monitor, width, height, rates, 64);
	if (count == 0)
		return 0;
	const int wanted = r_refreshRate != nullptr ? Dvar_GetInt(r_refreshRate) : 0;
	for (uint32_t i = 0; i < count; ++i)
		if (wanted > 0 && rates[i] == static_cast<uint32_t>(wanted))
			return rates[i];
	return rates[0];
}

// The display put in `width` x `height` at FullscreenRefreshRate's rate
void SetFullscreenDisplayMode(HMONITOR monitor, uint32_t width, uint32_t height)
{
	gfx::Win32_SetExclusiveMode(&gfx::g_renderer->device, monitor, width, height, FullscreenRefreshRate(monitor, width, height));
}

void UpdateDisplayRefreshRate()
{
	if (r_displayRefreshRate != nullptr)
		Dvar_SetIntFromSource(r_displayRefreshRate, static_cast<int>(gfx::Win32_CurrentRefreshRate(GameMonitor())),
		                      DVAR_SOURCE_INTERNAL);
}

// r_refreshRates for r_mode's resolution on the game's monitor
void UpdateRefreshRateList()
{
	if (r_refreshRates == nullptr || r_mode == nullptr)
		return;
	char text[64 * 6] = "";
	const int mode = Dvar_GetInt(r_mode);
	int width = 0, height = 0;
	const char *name = mode >= 0 ? DX(resolutionNameTable)[mode] : nullptr;  // "%ix%i"
	const char *x = name != nullptr ? strchr(name, 'x') : nullptr;
	if (x != nullptr)
	{
		width = atoi(name);
		height = atoi(x + 1);
	}
	if (width > 0 && height > 0)
	{
		uint32_t rates[64];
		const uint32_t count = gfx::Win32_RefreshRates(GameMonitor(), width, height, rates, 64);
		char *at = text;
		for (uint32_t i = 0; i < count; ++i)
			at += sprintf(at, i == 0 ? "%u" : " %u", rates[i]);
	}
	DvarValue value;
	value.string = text;
	Dvar_SetVariant(const_cast<dvar_t *>(r_refreshRates), value, DVAR_SOURCE_INTERNAL);
}

// The index of `width` x `height` in a list of unique modes, or -1
int FindMode(const int (*modes)[2], int modeCount, int width, int height)
{
	for (int i = 0; i < modeCount; ++i)
		if (modes[i][0] == width && modes[i][1] == height)
			return i;
	return -1;
}

// The default mode for a monitor: its native size (Win32_NativeSize), else its desktop size, else the largest listed
// (B0130: the original's default is the first, smallest mode, usually 800 x 600)
int NativeModeIndex(HMONITOR monitor, const int (*modes)[2], int modeCount)
{
	uint32_t width = 0, height = 0;
	int index = -1;
	if (gfx::Win32_NativeSize(monitor, &width, &height))
		index = FindMode(modes, modeCount, static_cast<int>(width), static_cast<int>(height));
	if (index < 0)
	{
		MONITORINFO info = {};
		info.cbSize = sizeof(info);
		if (GetMonitorInfoA(monitor, &info))
			index = FindMode(modes, modeCount, info.rcMonitor.right - info.rcMonitor.left, info.rcMonitor.bottom - info.rcMonitor.top);
	}
	if (index < 0)
	{
		index = 0;
		for (int i = 1; i < modeCount; ++i)
			if (static_cast<long long>(modes[i][0]) * modes[i][1] > static_cast<long long>(modes[index][0]) * modes[index][1])
				index = i;
	}
	return index;
}

// r_mode's index for the game monitor's native size (NativeModeIndex), set by R_PreCreateWindow
int s_nativeMode;

}  // namespace


// 14071E360 (Store only; name made up), Vulkan: the faithful description (src/gfx_d3d/r_init.cpp): the multisampling
// from r_aaSamples and the window's size, which is what the renderer reads of it. The enhanced Direct3D build's
// (enhanced/gfx_d3d/r_init.cpp: the flip model, P0005) asks DXGI whether it may tear; here the present mode decides
// that (r_vsync), so no DXGI factory is made.
void R_SetupSwapChainDesc(DXGI_SWAP_CHAIN_DESC *swapChainDesc, const GfxWindowParms *wndParms)
{
	DX(multiSampleType) = Dvar_GetInt(r_aaSamples);
	DX(multiSampleQuality) = 0;
	if (DX(multiSampleType) == 16)
	{
		DX(multiSampleType) = 4;
		DX(multiSampleQuality) = 16;
	}
	memset(swapChainDesc, 0, sizeof(*swapChainDesc));
	swapChainDesc->BufferDesc.Width = wndParms->displayWidth;
	swapChainDesc->BufferDesc.Height = wndParms->displayHeight;
	swapChainDesc->BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc->SampleDesc.Count = 1;
	swapChainDesc->BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc->BufferCount = 2;
	swapChainDesc->OutputWindow = wndParms->hwnd;
	swapChainDesc->Windowed = TRUE;
	swapChainDesc->Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
}

int R_CompareModes(const void *a, const void *b);  // 14071F580, the faithful one (src/gfx_d3d/r_init_store.cpp)

// 14071F5A0, Vulkan: R_PreCreateWindow without DXGI or a Direct3D device. The faithful function makes a Direct3D 11
// device on the first adapter that has outputs, only to list the outputs' modes and keep the device for
// R_CreateDeviceInternal, which releases it; here R_CreateDeviceInternal makes the renderer, so no device is made and
// dx.device and dx.context stay null until it does (it sets dx.context). The outputs are the monitors in
// EnumDisplayMonitors' order (MonitorFor's: the order r_monitor, r_mode1, r_mode2, ... count), at most 8; each one's
// modes are what Windows lists for its display device at 32 bits per pixel, as DXGI_MODE_DESCs (R8G8B8A8, the
// refresh rate in whole hertz, progressive or upper field first, scaling unspecified), at most 512 as dx.displayModes
// holds, chosen after the whole list is read (Win32_DisplayModes: every size keeps its highest rates, where the
// faithful function keeps DXGI's first 512 and loses the largest sizes, B0129). A monitor Windows lists no mode for
// has its current one (where the faithful function, in a remote session, has the desktop's). dx.vendorId is the
// primary display adapter's PCI vendor and NVAPI is not started: nothing in this build reads either. The rest is the
// faithful function's: the outputs' modes sorted, r_mode from the unique sizes of 800 x 600 or more (bounded here,
// B0126), r_mode1 ... from each monitor's, r_monitorCount, and the fatal error when there is no such size; except
// that r_mode's default (and r_mode1 ...'s) is the monitor's native size rather than the first, smallest one (B0130),
// and the refresh rate dvars are registered and filled (B0131).
void R_PreCreateWindow()
{
	// B0132: per-monitor DPI aware before the game's window is made, so sizes are the display's real pixels. The exe
	// declares no DPI awareness, so on a scaled display (a 2880x1620 laptop at 150%) Windows told it the desktop was
	// 1920x1080, sized its window in those units and stretched what it drew.
	static bool dpiAware;
	if (!dpiAware)
	{
		dpiAware = true;
		const BOOL set = SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
		Log("per-monitor DPI awareness %s (error %lu)", set ? "set" : "not set", static_cast<unsigned long>(set ? 0 : GetLastError()));
	}
	RegisterRefreshDvars();
	DX(adapterFullscreenWidth) = GetSystemMetrics(SM_CXSCREEN);
	DX(adapterFullscreenHeight) = GetSystemMetrics(SM_CYSCREEN);
	char adapterName[128];
	DX(vendorId) = gfx::Win32_PrimaryAdapter(adapterName, sizeof(adapterName));
	MonitorList list = {};
	EnumDisplayMonitors(nullptr, nullptr, CollectMonitor, reinterpret_cast<LPARAM>(&list));
	static gfx::Win32DisplayMode listed[512];
	HMONITOR outputMonitors[8] = {};  // each output's monitor
	DX(monitorCount) = 0;
	for (int monitor = 0; monitor < list.count && DX(monitorCount) < 8; ++monitor)
	{
		const uint32_t count = gfx::Win32_DisplayModes(list.monitors[monitor], listed, 512);
		if (count == 0)
			continue;  // gone since EnumDisplayMonitors
		const unsigned int output = DX(monitorCount)++;
		outputMonitors[output] = list.monitors[monitor];
		DX(displayModeCount)[output] = count;
		{
			uint32_t nativeWidth = 0, nativeHeight = 0;
			const bool native = gfx::Win32_NativeSize(list.monitors[monitor], &nativeWidth, &nativeHeight);
			MONITORINFO info = {};
			info.cbSize = sizeof(info);
			GetMonitorInfoA(list.monitors[monitor], &info);
			Log("monitor %u: %u modes kept, largest %ux%u, native %s%ux%u, desktop %ldx%ld at %u Hz", output + 1, count,
			    listed[count - 1].width, listed[count - 1].height, native ? "" : "(not reported) ", nativeWidth, nativeHeight,
			    info.rcMonitor.right - info.rcMonitor.left, info.rcMonitor.bottom - info.rcMonitor.top,
			    gfx::Win32_CurrentRefreshRate(list.monitors[monitor]));
		}
		for (uint32_t i = 0; i < count; ++i)
		{
			DXGI_MODE_DESC *mode = &DX(displayModes)[output][i];
			mode->Width = listed[i].width;
			mode->Height = listed[i].height;
			mode->RefreshRate.Numerator = listed[i].refreshHz;
			mode->RefreshRate.Denominator = 1;
			mode->Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			mode->ScanlineOrdering = listed[i].interlaced ? 2 : 1;  // upper field first, or progressive
			mode->Scaling = 0;                                       // unspecified
		}
	}

	int modes[512][2];
	int modeCount = 0;
	for (unsigned int monitor = 0; monitor < DX(monitorCount); ++monitor)
	{
		qsort(DX(displayModes)[monitor], DX(displayModeCount)[monitor], sizeof(DXGI_MODE_DESC), R_CompareModes);
		AddUniqueModes(monitor, modes, &modeCount, 512);
	}
	if (modeCount == 0)
		NoValidResolutions();
	char *text = DX(modeText);
	BuildModeNames(modes, modeCount, DX(resolutionNameTable), &text);
	s_nativeMode = NativeModeIndex(GameMonitor(), modes, modeCount);
	const dvar_t *existing = Dvar_FindMalleableVar("r_mode");
	r_mode = _Dvar_RegisterEnum("r_mode", DX(resolutionNameTable), s_nativeMode, 0x21);
	if (existing == nullptr)
		R_ValidateModeDvar(false);
	text = DX(monitorModeText);
	for (unsigned int monitor = 0; monitor < DX(monitorCount);)
	{
		int monitorModes = 0;
		AddUniqueModes(monitor, modes, &monitorModes, 512);
		if (monitorModes == 0)
			NoValidResolutions();
		BuildModeNames(modes, monitorModes, DX(monitorResolutionNameTable)[monitor], &text);
		const int defaultIndex = NativeModeIndex(outputMonitors[monitor], modes, monitorModes);
		++monitor;
		char dvarName[32];
		sprintf(dvarName, "r_mode%i", monitor);
		_Dvar_RegisterEnum(dvarName, DX(monitorResolutionNameTable)[monitor - 1], defaultIndex, 0x4000);
	}
	Dvar_SetIntFromSource(store_r_monitorCount, DX(monitorCount), DVAR_SOURCE_INTERNAL);
	UpdateRefreshRateList();
	UpdateDisplayRefreshRate();
	Log("r_mode %s (default %s, %d sizes), r_refreshRate %d, rates there: %s", DX(resolutionNameTable)[Dvar_GetInt(r_mode)],
	    DX(resolutionNameTable)[s_nativeMode], modeCount, Dvar_GetInt(r_refreshRate), r_refreshRates->current.string);
}

// 14071F490 (name made up), enhanced (B0130): r_mode from r_defaultMode when that names a listed mode, as the faithful
// function does; otherwise the game monitor's native size (R_PreCreateWindow's s_nativeMode) where the faithful one
// asks for the desktop's size and, when that isn't listed, leaves r_mode at its first, smallest mode.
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
	for (int i = 0; DX(resolutionNameTable)[i] != nullptr; ++i)
		if (defStr != nullptr && defStr[0] != 0 && strcmp(defStr, DX(resolutionNameTable)[i]) == 0)
		{
			Dvar_SetIntFromSource(r_mode, i, source);
			return;
		}
	int count = 0;
	while (DX(resolutionNameTable)[count] != nullptr)
		++count;
	if (s_nativeMode >= 0 && s_nativeMode < count)
		Dvar_SetIntFromSource(r_mode, s_nativeMode, source);
}

static void EnterExclusive();
// r_fullscreen 1 became 2 for want of exclusive fullscreen (R_CreateDeviceInternal): the window's parameters were made
// for mode 1, whose position (vid_xpos, vid_ypos) a borderless window must not take
static bool s_borderlessFallback;

void R_VkLogLine(const char *text, const char *more)
{
	Log("%s%s", text, more);
}

// 14071FEA0 (Store only; name made up), Vulkan: the renderer for `hwnd`, its swapchain at the description's size.
// Exclusive fullscreen is requested on r_monitor's monitor when wndParms asks for it, taken by R_SetFullscreenOutput,
// and the window minimized when it could not be had, as the Direct3D build does. The four constant buffers are not
// made: each command context's constant ring holds the constants (vk_context.h). Returns 0, or -1 when the machine
// can't run the renderer (it has said why).
HRESULT R_CreateDeviceInternal(HWND hwnd, int, DXGI_SWAP_CHAIN_DESC *swapChainDesc, const GfxWindowParms *wndParms)
{
	swapChainDesc->OutputWindow = hwnd;
	r_vkModelInstancing = _Dvar_RegisterBool("r_vkModelInstancing", true, 0, "Draw runs of the same static model as one batch (Vulkan and Direct3D 12)");
	// registered as the Direct3D build does, but off by default: the Vulkan renderer compiles every pipeline at load,
	// so there is nothing to warm (the Direct3D build turns it on for AMD's driver)
	r_shaderWarming = _Dvar_RegisterBool("r_shaderWarming", false, 0, "");
	DX(needsShaderWarming) = Dvar_GetBool(r_shaderWarming);
	DX(adapterFullscreenWidth) = GetSystemMetrics(SM_CXSCREEN);
	DX(adapterFullscreenHeight) = GetSystemMetrics(SM_CYSCREEN);
	Log("renderer for %ux%u, r_fullscreen %d, %d samples%s", swapChainDesc->BufferDesc.Width, swapChainDesc->BufferDesc.Height,
	    Dvar_GetInt(r_fullscreen), DX(multiSampleType), gfx::g_renderer != nullptr ? " (kept)" : "");
	if (gfx::g_renderer == nullptr)
	{
		void *memory = VirtualAlloc(nullptr, sizeof(gfx::Renderer) + SHADER_ARENA_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		if (memory == nullptr)
		{
			Report(API_NAME ": no memory for the renderer");
			return -1;
		}
		gfx::Renderer *renderer = static_cast<gfx::Renderer *>(memory);
		static gfx::Host host;
		if (!gfx::Win32_InitHost(&host, hwnd, Report))
			return -1;
		int monitorIndex = 0;
		const HMONITOR monitor = MonitorFor(Dvar_GetInt(r_monitor), hwnd, &monitorIndex);
		gfx::RendererDesc desc = {};
		desc.host = &host;
		desc.swapchain.width = swapChainDesc->BufferDesc.Width;
		desc.swapchain.height = swapChainDesc->BufferDesc.Height;
		desc.swapchain.vsync = Dvar_GetBool(r_vsync);
		desc.swapchain.hdrPeak = Hdr_Wanted(monitor) ? Hdr_Peak() : 0.0f;  // P0194
		desc.swapchain.next = gfx::Win32_FullScreenRequest(&s_fullScreenRequest, monitor, wndParms->fullscreen);
		desc.swapchain.refusedNext = wndParms->fullscreen ? gfx::Win32_FullScreenRequest(&s_borderlessRequest, monitor, false) : nullptr;
		desc.msaaSamples = DX(multiSampleType);
		desc.shaderArena = static_cast<unsigned char *>(memory) + sizeof(gfx::Renderer);
		desc.shaderArenaSize = SHADER_ARENA_SIZE;
		desc.deferredContexts = gfx::RENDERER_DEFERRED_CONTEXTS;
		desc.deferredRingSize = DEFERRED_RING_SIZE;
		if (!gfx::CreateRenderer(renderer, &desc))
		{
			Report(API_NAME ": the renderer could not be made (the line before says why)");
			VirtualFree(memory, 0, MEM_RELEASE);
			return -1;
		}
		Log("renderer made: swapchain %ux%u", renderer->device.swapchain.extent.width, renderer->device.swapchain.extent.height);
		gfx::g_renderer = renderer;
		if (desc.swapchain.hdrPeak > 0.0f)
			Hdr_Settled(renderer->device.swapchain.hdr);
		Log("HDR: r_hdr picture %s, peak %d nits", g_hdr ? "on" : "off", static_cast<int>(Hdr_Peak()));
		R_VkInitLatency();  // P0165, P0166
	}
	// r_aaSamples as the device can take it: the engine picks its resolve shaders by DX(multiSampleType), so it is the
	// count the targets are made with. Direct3D 11 hardware takes every count the menu offers; a Vulkan device that
	// doesn't gets the most it takes below it, as the Direct3D build falls back to 1 where NVAPI is missing.
	{
		const uint32_t wanted = DX(multiSampleType) != 0 ? DX(multiSampleType) : 1u;
		const uint32_t samples = gfx::SupportedSamples(&gfx::g_renderer->device, wanted);
		DX(multiSampleType) = samples;
		gfx::g_renderer->textures.msaaSamples = samples;
	}
	// the render thread's context where the Direct3D build keeps the immediate context, and the renderer's device where
	// it keeps its device: every call made on either is replaced (docs/vulkan-renderer.md), and the exe's own code
	// tests dx.device for whether there is a device (R_Init: a restart that kept the window only resets the device;
	// DB_UnbindRenderState: the streams are cleared only with one). DX(swapChain) stays null.
	DX(context) = reinterpret_cast<ID3D11DeviceContext *>(&gfx::g_renderer->immediate);
	DX(device) = reinterpret_cast<ID3D11Device *>(&gfx::g_renderer->device);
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
	if (wndParms->fullscreen && !gfx::g_renderer->device.fullScreenExclusive)
	{
		// a driver with no exclusive fullscreen at all can't do r_fullscreen 1 (docs/vulkan-renderer.md, "Decided"):
		// said so, and the game is a borderless window covering the monitor (r_fullscreen 2, R_InitHardware sets the
		// mode and the window up just after this returns), rather than minimized for good, which is what failing to
		// take the display does (and would do again every frame, RB_SwapBuffers)
		Report(API_NAME ": this graphics driver has no exclusive fullscreen (VK_EXT_full_screen_exclusive): r_fullscreen 1 "
		       "is not available with it, so the game runs in a borderless window covering the monitor (r_fullscreen 2)");
		s_borderlessFallback = true;
		DvarValue borderless;
		borderless.integer = 2;
		Dvar_SetVariant(const_cast<dvar_t *>(r_fullscreen), borderless, DVAR_SOURCE_INTERNAL);
	}
	else if (wndParms->fullscreen && gfx::g_renderer->device.exclusiveRefused)
	{
		// the driver has the extension but refused the exclusive swapchain (CreateSwapchain made a borderless one, and
		// t6_vulkan.log has the VkResult): as above, a borderless window covering the monitor
		Report(API_NAME ": exclusive fullscreen was refused by the driver for this window: the game runs in a borderless "
		       "window covering the monitor (r_fullscreen 2)");
		s_borderlessFallback = true;
		DvarValue borderless;
		borderless.integer = 2;
		Dvar_SetVariant(const_cast<dvar_t *>(r_fullscreen), borderless, DVAR_SOURCE_INTERNAL);
	}
	else if (wndParms->fullscreen)
	{
		EnterExclusive();  // R_SetFullscreenOutput, made here: the device is being made on the thread that will own it
		if (!gfx::g_renderer->device.exclusiveHeld)
		{
			Report(API_NAME ": exclusive fullscreen could not be had on this display (VK_EXT_full_screen_exclusive)");
			ShowWindow(wndParms->hwnd, SW_MINIMIZE);
		}
	}
	return 0;
}

// Exclusive fullscreen, entered and left on the render thread only (the swapchain is the render thread's: Vulkan has no
// thread-safe SetFullscreenState). From another thread (the window procedure) the change is asked for here and made
// before the render thread's next frame (R_VkApplyFullscreenRequest, from RB_RenderThreadDrawFrame).
static volatile int s_fullscreenRequest;  // 0 nothing asked, 1 enter, 2 leave

static void EnterExclusive()
{
	gfx::Renderer *renderer = gfx::g_renderer;
	int monitorIndex = 0;
	const HMONITOR monitor = MonitorFor(Dvar_GetInt(r_monitor), static_cast<HWND>(renderer->device.host.window), &monitorIndex);
	// the display in the buffers' mode, and a swapchain made with the request for that monitor (one made for a window
	// disallows exclusive fullscreen), then the display taken
	// at r_refreshRate, or the highest rate the monitor lists at that size (B0131)
	SetFullscreenDisplayMode(monitor, renderer->swapchainDesc.width, renderer->swapchainDesc.height);
	renderer->swapchainDesc.next = gfx::Win32_FullScreenRequest(&s_fullScreenRequest, monitor, true);
	renderer->swapchainDesc.refusedNext = gfx::Win32_FullScreenRequest(&s_borderlessRequest, monitor, false);
	if (!renderer->device.exclusiveRequested || renderer->device.swapchain.extent.width != renderer->swapchainDesc.width
		|| renderer->device.swapchain.extent.height != renderer->swapchainDesc.height)
		gfx::RendererRemakeSwapchain(renderer);
	gfx::AcquireFullScreenExclusive(&renderer->device);
#ifdef T6_D3D12
	// DXGI changes the mode of a display it holds, and not before
	SetFullscreenDisplayMode(monitor, renderer->swapchainDesc.width, renderer->swapchainDesc.height);
#endif
	Dvar_SetIntFromSource(r_currentMonitor, monitorIndex, DVAR_SOURCE_INTERNAL);
	RB_SetGammaRamp();
	UpdateDisplayRefreshRate();
	Log("exclusive fullscreen %ux%u on monitor %d: %s, display at %d Hz", renderer->swapchainDesc.width,
	    renderer->swapchainDesc.height, monitorIndex, renderer->device.exclusiveHeld ? "held" : "not held",
	    Dvar_GetInt(r_displayRefreshRate));
}

// What SetFullscreenState(FALSE) does: the display given back with its own mode and gamma ramp, and the next swapchain
// made for a window.
static void LeaveExclusive()
{
	gfx::Renderer *renderer = gfx::g_renderer;
	gfx::ReleaseFullScreenExclusive(&renderer->device);
	gfx::Win32_RestoreGammaRamp(static_cast<HWND>(renderer->device.host.window));
	gfx::Win32_RestoreDisplayMode();
	int monitorIndex = 0;
	const HMONITOR monitor = MonitorFor(Dvar_GetInt(r_monitor), static_cast<HWND>(renderer->device.host.window), &monitorIndex);
	renderer->swapchainDesc.next = gfx::Win32_FullScreenRequest(&s_fullScreenRequest, monitor, false);
	renderer->swapchainDesc.refusedNext = nullptr;
	renderer->swapchainStale = true;
	UpdateDisplayRefreshRate();
}

// Asked for from any thread; made now when called on the render thread.
void R_VkRequestFullscreen(bool enter)
{
	__atomic_store_n(&s_fullscreenRequest, enter ? 1 : 2, __ATOMIC_RELEASE);
	if (Sys_IsRenderThread())
		R_VkApplyFullscreenRequest();
}

void R_VkApplyFullscreenRequest()
{
	const int request = __atomic_exchange_n(&s_fullscreenRequest, 0, __ATOMIC_ACQ_REL);
	gfx::Renderer *renderer = gfx::g_renderer;
	if (request == 0 || renderer == nullptr || renderer->device.recording)
	{
		if (request != 0)
			__atomic_store_n(&s_fullscreenRequest, request, __ATOMIC_RELEASE);  // after this frame
		return;
	}
	if (request == 1)
		EnterExclusive();
	else
		LeaveExclusive();
}

// 140720E00 (name made up), Vulkan: exclusive fullscreen on r_monitor's monitor (EnterExclusive above, on the render
// thread), r_currentMonitor set and the gamma ramp applied, as the faithful function does.
void R_SetFullscreenOutput()
{
	if (gfx::g_renderer == nullptr)
		return;
	R_VkRequestFullscreen(true);
}

// 14071F190, Vulkan: r_monitor's monitor (EnumDisplayMonitors' order, as R_SetFullscreenOutput takes it); 0 or a number
// past the last is the first, as DXGI's output 0 is in the faithful function. Before there is a device the faithful
// function answers with the primary display's size, and so does this.
void R_GetMonitorDimensions(int *x, int *y, int *width, int *height)
{
	const int monitorIdx = Dvar_GetInt(r_monitor);
	if (gfx::g_renderer == nullptr)
	{
		*x = 0;
		*y = 0;
		*width = GetSystemMetrics(0);
		*height = GetSystemMetrics(1);
		return;
	}
	MonitorList list = {};
	EnumDisplayMonitors(nullptr, nullptr, CollectMonitor, reinterpret_cast<LPARAM>(&list));
	const int index = monitorIdx - 1 >= 0 ? monitorIdx - 1 : 0;
	MONITORINFO mi = {};
	mi.cbSize = sizeof(MONITORINFO);
	if (index < list.count && GetMonitorInfoA(list.monitors[index], &mi))
	{
		*x = mi.rcMonitor.left;
		*y = mi.rcMonitor.top;
		*width = mi.rcMonitor.right - mi.rcMonitor.left;
		*height = mi.rcMonitor.bottom - mi.rcMonitor.top;
	}
	else
	{
		Dvar_SetIntFromSource(r_currentMonitor, 0, DVAR_SOURCE_INTERNAL);
		*x = 0;
		*y = 0;
		*width = DX(adapterFullscreenWidth);
		*height = DX(adapterFullscreenHeight);
	}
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
	gfx::Renderer *renderer = gfx::g_renderer;
	for (int type = 0; type < 4; ++type)
		for (int i = 0; i < 33; ++i)
			DX(cmdBuf)[type].context[i] = reinterpret_cast<ID3D11DeviceContext *>(&renderer->deferred[type * 33 + i]);
	if (r_fullscreen != nullptr && Dvar_GetInt(r_fullscreen) == 2)
	{
		R_SetDefaultModeDvar();
		GfxWindowParms placed = *wndParms;
		if (s_borderlessFallback)
		{
			// at the monitor's corner, as the exe places a window it makes for mode 2
			int width = 0, height = 0;
			R_GetMonitorDimensions(&placed.x, &placed.y, &width, &height);
			store_wndParms.x = placed.x;
			store_wndParms.y = placed.y;
			s_borderlessFallback = false;
		}
		R_UpdateWindowStyle(&placed);
	}
	else if (r_fullscreen == nullptr || Dvar_GetInt(r_fullscreen) == 0)
	{
		R_UpdateWindowStyle(wndParms);  // P0119: the window's minimise button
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
	// B0056: 0.9 only when no brightness was set yet; a restart keeps the player's
	if (store_gammaBrightness == 0.0f)
		store_gammaBrightness = 0.9f;
	Dvar_SetFloatFromSource(r_brightness, store_gammaBrightness, DVAR_SOURCE_INTERNAL);
	s_gammaNeedUpdate = true;
	R_InitScene();
	store_14071E6E0();
	DX(windows)[DX(windowCount)].hwnd = wndParms->hwnd;
	DX(windows)[DX(windowCount)].width = wndParms->displayWidth;
	DX(windows)[DX(windowCount)].height = wndParms->displayHeight;
	++DX(windowCount);
	return true;
}
// R_CreateForInitOrReset and R_ReleaseDxResources: what the device holds besides the targets.
GfxImage *Image_AllocProg(int index, unsigned char category, unsigned char semantic);
extern "C" void Store_ImageSetup(GfxImage *image, int width, int height, int depth, unsigned flags, unsigned format, void *data);
void R_InitDynamicVertexBufferState(GfxVertexBufferState *state, int bytes);
void R_InitRenderTargets();
void RB_InitOcclusionQueries();
void R_CreateParticleCloudBuffer();
unsigned short RB_AllocOcclusionQuery(int localClientNum, const float *position, bool isWorldPos, float depthBias);
void RB_ResetCoronas();
void R_ShutdownRenderTargets();
void R_FreeRenderBuffers();
extern GfxIndexBufferState store_dynamicIndexBufferPool[2];
extern const dvar_t *store_r_loadForRenderer;

namespace {

ID3D11Query *MakeQuery(uint32_t kind)
{
	return reinterpret_cast<ID3D11Query *>(gfx::CreateQuery(&gfx::g_renderer->queries, kind));
}

void ReleaseQuery(ID3D11Query *query)
{
	gfx::ReleaseQuery(&gfx::g_renderer->queries, reinterpret_cast<gfx::Query *>(query), gfx::g_renderer->device.frameNumber);
}

void ReleaseBuffer(ID3D11Buffer *buffer)
{
	gfx::ReleaseEngineBuffer(&gfx::g_renderer->buffers, reinterpret_cast<gfx::EngineBuffer *>(buffer), gfx::g_renderer->device.frameNumber);
}

}  // namespace

// 14071EA30, Vulkan: the faithful function's work in its order, the device calls replaced: the model lighting's staging
// volumes are CPU-written staging textures (vk_texture.h), the dynamic index buffers dynamic engine buffers, the fences
// event queries and the occlusion queries occlusion queries (vk_query.h).
bool R_CreateForInitOrReset()
{
	gfx::Renderer *const renderer = gfx::g_renderer;
	R_InitRenderTargets();
	RB_InitOcclusionQueries();
	// RB_StreamInit
	for (int i = 0; i < 32; ++i)
	{
		char name[64];
		Com_sprintf(name, sizeof(name), "%s%d", "streaming_temp_image_", i);
		GfxImage *const image = Image_Register(name, 0);
		if (image == nullptr)  // B0057
		{
			Com_Printf(8, "^1The image %s is missing\n", name);
			R_FatalInitError();
		}
		s_tempRenderTargets[i].image = image;
		image->streaming = 3;
		s_tempRenderTargets[i].pad = -1;
		s_tempRenderTargets[i].inUse = 0;
	}
	if (!g_allocateMinimalResources)
	{
		R_InitRenderBuffers();
		// R_InitModelLightingImage: the image, and two staging copies the lighting is written into (R8G8B8A8_UNORM)
		modelLightGlob.image = Image_AllocProg(0x19, 4, 1);
		Store_ImageSetup(modelLightGlob.image, 0x200, static_cast<int>(modelLightGlob.imageHeight), 4, 10, 0x1c, nullptr);
		for (int i = 0; i < 2; ++i)
			modelLightGlob.stagingImages[i] = gfx::CreateStagingTexture(&renderer->textures, 0x200, modelLightGlob.imageHeight, 4, 0x1c);
		modelLightGlob.currentImage = 0;
	}
	// R_CreateDynamicBuffers
	for (int i = 0; i < 2; ++i)
		R_InitDynamicVertexBufferState(&store_dynamicVertexBufferPool[i], 0x1400000);
	for (int i = 0; i < 2; ++i)
	{
		store_dynamicIndexBufferPool[i].used = 0;
		store_dynamicIndexBufferPool[i].total = 0xC000;
		if (store_r_loadForRenderer != nullptr && Dvar_GetBool(store_r_loadForRenderer))
			store_dynamicIndexBufferPool[i].buffer = reinterpret_cast<ID3D11Buffer *>(
				gfx::CreateEngineBuffer(&renderer->buffers, 0x18000, gfx::ENGINE_INDEX_BUFFER, true, nullptr));
	}
	if (!g_allocateMinimalResources)
		R_CreateParticleCloudBuffer();
	// the fences: event queries
	DX(nextFence) = 0;
	DX(flushGpuQuery) = MakeQuery(gfx::QUERY_EVENT);
	if (DX(flushGpuQuery) == nullptr)
		return false;
	for (unsigned i = 0; i < 8; ++i)
	{
		DX(fencePool)[i] = MakeQuery(gfx::QUERY_EVENT);
		if (DX(fencePool)[i] == nullptr)
			return false;
	}
	// RB_AllocOcclusionQueries: a query that can't be created is left null
	EnterCriticalSection(&s_criticalSectionOcclusionQuery);
	for (int i = 0; i < 40; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			s_occlusionQueries[i].query[j] = MakeQuery(gfx::QUERY_OCCLUSION);
			s_occlusionQueries[i].issued[j] = false;
		}
	}
	LeaveCriticalSection(&s_criticalSectionOcclusionQuery);
	if (!g_allocateMinimalResources)
	{
		// RB_AllocSunSpriteQueries; the position argument is dead in the Store build
		for (unsigned view = 0; view < gfxCfg.maxClientViews; ++view)
			sunFlareArray[view].occlusionQueryHandle = RB_AllocOcclusionQuery(static_cast<int>(view), nullptr, false, 0.0f);
		for (unsigned view = 0; view < gfxCfg.maxClientViews; ++view)
		{
			for (int i = 0; i < 16; ++i)
				RB_AllocSunFlareQueries(&coronaState[view].active[i]);
			for (int i = 0; i < 16; ++i)
				RB_AllocSunFlareQueries(&coronaState[view].pending[i]);
		}
		RB_ResetCoronas();
		for (int i = 0; i < 4; ++i)
			store_pixelCountQueries[i] = MakeQuery(gfx::QUERY_OCCLUSION);
	}
	return true;
}

// 14071EE90, Vulkan: the faithful release, with the device's objects given back to the renderer. Three things the
// faithful function never releases, so that every device reset leaks them, are released here (bugs.tsv B0123): the
// dynamic index buffers, the model lighting's staging volumes (and R_FreeRenderBuffers' index buffers, in its Vulkan
// version). dx.backBuffer is always null in the Vulkan build.
void R_ReleaseDxResources()
{
	gfx::Renderer *const renderer = gfx::g_renderer;
	DX(backBuffer) = nullptr;
	for (int i = 0; i < DX(windowCount); ++i)
	{
		DX(windows)[i].swapChain = nullptr;  // the original's one release of the swap chain; null here
	}
	R_ShutdownRenderTargets();
	if (modelLightGlob.image != nullptr)
	{
		Image_Release(modelLightGlob.image);
		modelLightGlob.image = nullptr;
	}
	for (int i = 0; i < 2; ++i)
	{
		gfx::ReleaseStagingTexture(&renderer->textures, static_cast<gfx::StagingTexture *>(modelLightGlob.stagingImages[i]), renderer->device.frameNumber);
		modelLightGlob.stagingImages[i] = nullptr;
	}
	for (int i = 0; i < 2; ++i)
	{
		if (store_dynamicVertexBufferPool[i].buffer != nullptr)
		{
			ReleaseBuffer(store_dynamicVertexBufferPool[i].buffer);
			store_dynamicVertexBufferPool[i].buffer = nullptr;
		}
		if (store_dynamicIndexBufferPool[i].buffer != nullptr)
		{
			ReleaseBuffer(store_dynamicIndexBufferPool[i].buffer);
			store_dynamicIndexBufferPool[i].buffer = nullptr;
		}
	}
	if (store_particleCloudVertexBuffer != nullptr)
	{
		ReleaseBuffer(store_particleCloudVertexBuffer);
		store_particleCloudVertexBuffer = nullptr;
	}
	if (store_particleCloudIndexBuffer != nullptr)
	{
		ReleaseBuffer(store_particleCloudIndexBuffer);
		store_particleCloudIndexBuffer = nullptr;
	}
	if (!g_allocateMinimalResources)
		R_FreeRenderBuffers();
	if (DX(flushGpuQuery) != nullptr)
	{
		ReleaseQuery(DX(flushGpuQuery));
		DX(flushGpuQuery) = nullptr;
	}
	for (int i = 0; i < 8; ++i)
	{
		if (DX(fencePool)[i] != nullptr)
		{
			ReleaseQuery(DX(fencePool)[i]);
			DX(fencePool)[i] = nullptr;
		}
	}
	for (int i = 0; i < 4; ++i)
	{
		const unsigned short handle = sunFlareArray[i].occlusionQueryHandle;
		if (handle != 0xFFFFu)
		{
			EnterCriticalSection(&s_criticalSectionOcclusionQuery);
			s_occlusionQueries[handle].enabled = false;
			LeaveCriticalSection(&s_criticalSectionOcclusionQuery);
			sunFlareArray[i].occlusionQueryHandle = 0xFFFFu;
		}
	}
	for (unsigned client = 0; client < gfxCfg.maxClientViews; ++client)
	{
		for (int i = 0; i < 16; ++i)
			RB_FreeSunFlareQueries(&coronaState[client].active[i]);
		for (int i = 0; i < 16; ++i)
			RB_FreeSunFlareQueries(&coronaState[client].pending[i]);
	}
	EnterCriticalSection(&s_criticalSectionOcclusionQuery);
	for (int i = 0; i < 40; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			if (s_occlusionQueries[i].query[j] != nullptr)
			{
				ReleaseQuery(s_occlusionQueries[i].query[j]);
				s_occlusionQueries[i].query[j] = nullptr;
			}
		}
	}
	LeaveCriticalSection(&s_criticalSectionOcclusionQuery);
	for (int i = 0; i < 4; ++i)
	{
		if (store_pixelCountQueries[i] != nullptr)
		{
			ReleaseQuery(store_pixelCountQueries[i]);
			store_pixelCountQueries[i] = nullptr;
		}
	}
}

// R_CheckAndApplyVidRestart, Vulkan.
void R_SetWndParms(GfxWindowParms *wndParms);
void R_UpdateWindowStyle(const GfxWindowParms *wndParms);
extern const dvar_t *store_r_previousFullscreen;

static int R_FullscreenMode()
{
	return r_fullscreen != nullptr ? Dvar_GetInt(r_fullscreen) : 0;
}

// The faithful R_LeaveFullscreen: out of exclusive fullscreen (LeaveExclusive above, on this, the render thread) and
// the window's frame put back, the window's own size messages ignored meanwhile.
static void LeaveFullscreen()
{
	GfxWindowParms wndParms;
	DX(ignoreResize) = true;
	R_SetWndParms(&wndParms);
	wndParms.hwnd = DX(windows)[0].hwnd;
	LeaveExclusive();
	R_UpdateWindowStyle(&wndParms);
	DX(ignoreResize) = false;
}

// IDXGISwapChain::ResizeTarget: in exclusive fullscreen the display's mode, in a window the window's client area; the
// swapchain follows at the next frame.
static void ResizeTarget(const DXGI_MODE_DESC *mode)
{
	gfx::Renderer *renderer = gfx::g_renderer;
	renderer->swapchainDesc.width = mode->Width;
	renderer->swapchainDesc.height = mode->Height;
	renderer->swapchainStale = true;
	const HWND window = static_cast<HWND>(renderer->device.host.window);
	if (renderer->device.exclusiveHeld)
	{
		int monitorIndex = 0;
		SetFullscreenDisplayMode(MonitorFor(Dvar_GetInt(r_monitor), window, &monitorIndex), mode->Width, mode->Height);
		UpdateDisplayRefreshRate();
		UpdateRefreshRateList();
		return;
	}
	RECT rect = {0, 0, static_cast<LONG>(mode->Width), static_cast<LONG>(mode->Height)};
	AdjustWindowRect(&rect, static_cast<DWORD>(GetWindowLongA(window, GWL_STYLE)), FALSE);
	SetWindowPos(window, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
	UpdateRefreshRateList();
}

// 140721060 (name made up), Vulkan: the faithful function with its swap chain calls the renderer's (ResizeTarget,
// LeaveFullscreen above; R_SetFullscreenOutput's Vulkan version). Its quirks are kept (bugs.tsv B0061, B0062).
void R_CheckAndApplyVidRestart()
{
    if(!DX(vidRestart)){
        return;
    }
    bool fullscreenChanged=false,modeChanged=false,aaChanged=false,monitorChanged;
    if(!Dvar_ValuesEqual(static_cast<dvarType_t>(r_fullscreen->type),r_fullscreen->current,r_fullscreen->latched)){
        if(R_FullscreenMode()!=0){
            Dvar_SetIntFromSource(store_r_previousFullscreen,R_FullscreenMode(),DVAR_SOURCE_INTERNAL);
        }
        Dvar_SetVariant(const_cast<dvar_t *>(r_fullscreen),r_fullscreen->latched,DVAR_SOURCE_INTERNAL);
        fullscreenChanged=true;
        if(R_FullscreenMode()==2){
            // borderless: out of exclusive fullscreen first, and the mode becomes the monitor's own
            modeChanged=true;
            LeaveFullscreen();
            R_SetDefaultModeDvar();
        }
    }
    if(!Dvar_ValuesEqual(static_cast<dvarType_t>(r_aaSamples->type),r_aaSamples->current,r_aaSamples->latched)){
        Dvar_SetVariant(const_cast<dvar_t *>(r_aaSamples),r_aaSamples->latched,DVAR_SOURCE_INTERNAL);
        aaChanged=true;
    }
    if(!Dvar_ValuesEqual(static_cast<dvarType_t>(r_mode->type),r_mode->current,r_mode->latched)){
        Dvar_SetVariant(const_cast<dvar_t *>(r_mode),r_mode->latched,DVAR_SOURCE_INTERNAL);
        modeChanged=true;
    }
    GfxWindowParms wndParms;
    DXGI_SWAP_CHAIN_DESC swapChainDesc;
    if(!Dvar_ValuesEqual(static_cast<dvarType_t>(r_monitor->type),r_monitor->current,r_monitor->latched)){
        Dvar_SetVariant(const_cast<dvar_t *>(r_monitor),r_monitor->latched,DVAR_SOURCE_INTERNAL);
        monitorChanged=true;
        R_SetWndParms(&wndParms);
        wndParms.hwnd=DX(windows)[0].hwnd;
        R_SetupSwapChainDesc(&swapChainDesc,&wndParms);
        if(R_FullscreenMode()==1){
            // exclusive fullscreen moves to the other monitor: out, a second's wait (bugs.tsv B0061), the window
            // moved there, and in again on r_monitor's output. Nothing else that changed is applied this time
            // except the antialiasing flag (bugs.tsv B0062).
            LeaveFullscreen();
            Sleep(1000);
            // P0119 (B0062): whatever changed with it, the buffers are made again for the new monitor; the original left
            // that to the window's size message unless the antialiasing changed
            DX(needResizeBuffers) = true;
            R_UpdateWindowStyle(&wndParms);
            ResizeTarget(&swapChainDesc.BufferDesc);
            R_SetFullscreenOutput();
            ResizeTarget(&swapChainDesc.BufferDesc);
            if(DX(resolutionCallback)!=nullptr){
                DX(resolutionCallback)(false);
            }
            DX(vidRestart)=false;
            return;
        }
    }else{
        R_SetWndParms(&wndParms);
        wndParms.hwnd=DX(windows)[0].hwnd;
        R_SetupSwapChainDesc(&swapChainDesc,&wndParms);
        monitorChanged=false;
    }
    if(aaChanged){
        DX(needResizeBuffers)=true;
    }
    if(modeChanged){
        ResizeTarget(&swapChainDesc.BufferDesc);
    }
    if(fullscreenChanged){
        if(R_FullscreenMode()==1){
            R_SetFullscreenOutput();
        }else{
            LeaveFullscreen();
            DX(needResizeBuffers)=true;
        }
        R_UpdateWindowStyle(&wndParms);
        if(!modeChanged){
            R_StoreWindowSettings(&wndParms);
            DX(needResizeBuffers)=true;
            if(DX(resolutionCallback)!=nullptr){
                DX(resolutionCallback)(true);
            }
        }
        // again with no refresh rate, as DXGI asks after a fullscreen switch
        swapChainDesc.BufferDesc.RefreshRate.Numerator=0;
        swapChainDesc.BufferDesc.RefreshRate.Denominator=0;
        ResizeTarget(&swapChainDesc.BufferDesc);
    }else if(monitorChanged){
        R_UpdateWindowStyle(&wndParms);
    }
    if(DX(resolutionCallback)!=nullptr){
        DX(resolutionCallback)(false);
    }
    DX(vidRestart)=false;
}
// R_ShutdownInternal, Vulkan.
void R_SyncRenderThread();                         // 14071B7F0
void R_UnregisterCmds();                           // 14076BCD0
void store_140216140();                            // (name made up) called before the device's resources go
void store_140727FA0(int,bool);                    // (names made up) the stream threads' shutdown: 1443C552D and
void store_140728410(bool);                        // the critical sections at 1441FBAB0 / 1441FBB00
extern HANDLE store_144070008;
extern bool store_rendererInitialized;             // 1427E7511 (name made up): set at the end of R_Init's device set-up
extern int store_shutdownDestroyWindow;            // 1443C97DC (name made up): R_Shutdown's argument (1401AEDA0)
extern int store_rendererRegistered;               // 1443E5E90 (name made up)
// (names made up) the loaded world's vertex buffers and their sizes: the one GfxWorld's draw.vd0 and vd1, in the
// asset pool, addressed directly. A null buffer with a size faults here: bugs.tsv B0082
extern int store_worldVertexDataSize0;
extern void *store_worldVb0;
extern int store_worldVertexDataSize1;
extern void *store_worldVb1;
extern void *store_142C402E0;
extern void *store_142C3E760;
extern bool store_streamThreadsStarted;            // 1443C552D (name made up)
extern int store_14283DFC0;
extern void *store_14283DFD8;
extern CinematicTextureSet store_cinematicTextures;  // 142C64738 (name made up)
extern void *store_1427E6A50[7];                   // (names made up) VirtualAlloc'd in the device set-up (14071E6E0)
extern void *store_1427E6A88;
extern void *store_1427E6A90;
extern void *store_14266ADE0[];                    // two per client view (gfxCfg.maxClientViews)
extern void *store_1427E6A98[];


// The renderer destroyed (R_ShutdownInternal's release of the device): the display given back first.
static void R_VkDestroyRenderer()
{
	gfx::Renderer *renderer = gfx::g_renderer;
	if (renderer->device.exclusiveHeld)
		gfx::ReleaseFullScreenExclusive(&renderer->device);
	gfx::Win32_RestoreGammaRamp(static_cast<HWND>(renderer->device.host.window));
	gfx::Win32_RestoreDisplayMode();
	R_VkShutdownLatency();
	gfx::DestroyRenderer(renderer);
	gfx::g_renderer = nullptr;
	VirtualFree(renderer, 0, MEM_RELEASE);
	DX(context) = nullptr;
	DX(device) = nullptr;  // no device: the next R_Init makes the window and the renderer again
	for (int type = 0; type < 4; ++type)
		for (int i = 0; i < 33; ++i)
			DX(cmdBuf)[type].context[i] = nullptr;
}

// 140721860, Vulkan: the faithful shutdown with the device's release the renderer's (R_VkDestroyRenderer).
void R_ShutdownInternal()
{
    if(!store_rendererInitialized){
        return;
    }
    R_SyncRenderThread();
    EnterCriticalSection(&s_criticalSectionDxDevice);
    store_rendererInitialized=false;
    ResetEvent(store_144070008);
    r_glob.startedRenderThread=false;
    if(gfx::g_renderer!=nullptr){
        R_ClearAllStreamSources(&gfxCmdBufState.prim);
    }
    store_rendererRegistered=0;
    if(store_world!=nullptr){
        R_ResetModelLighting();
    }
    // the world's vertex buffers (Load_VertexBuffer); without a renderer they went with it
    if(gfx::g_renderer!=nullptr){
        ReleaseBuffer(static_cast<ID3D11Buffer *>(store_worldVb0));
        ReleaseBuffer(static_cast<ID3D11Buffer *>(store_worldVb1));
    }
    store_worldVb0=nullptr;
    store_worldVb1=nullptr;
    store_world=nullptr;
    __builtin_memset(gfxDrawConsts.outdoorLookupMatrix,0,sizeof(gfxDrawConsts.outdoorLookupMatrix));
    g_worldDraw=nullptr;
    store_worldVertexDataSize0=0;
    store_worldVertexDataSize1=0;
    store_142C402E0=nullptr;
    R_ResetModelLighting();
    store_world=nullptr;
    store_142C3E760=nullptr;
    if(store_shutdownDestroyWindow!=0){  // B0083: what is freed is forgotten
        if(store_streamThreadsStarted){
            store_streamThreadsStarted=false;
            store_140727FA0(0,true);
            store_14283DFC0=0;
            store_140728410(true);
            BinkMoviePlayer::R_Cinematic_ReleaseImages(&store_cinematicTextures);
            free(store_14283DFD8);
            store_14283DFD8=nullptr;
        }
        store_140216140();
        R_ReleaseDxResources();
        while(DX(windowCount)!=0){
            --DX(windowCount);
            if(IsWindow(DX(windows)[DX(windowCount)].hwnd)){
                DestroyWindow(DX(windows)[DX(windowCount)].hwnd);
            }
            DX(windows)[DX(windowCount)].hwnd=nullptr;
        }
        Store_ReleaseStateObjects();
        if(gfx::g_renderer!=nullptr){
            // the device: the display's own mode and gamma ramp back first, then the renderer and its memory
            R_VkDestroyRenderer();
        }
        for(int i=0;i<4;++i){
            VirtualFree(modelLightGlob.pixelFreeBits[i],0,0x8000u);
            modelLightGlob.pixelFreeBits[i]=nullptr;
        }
        VirtualFree(modelLightGlob.lightingOrigins,0,0x8000u);
        modelLightGlob.lightingOrigins=nullptr;
        VirtualFree(modelLightGlob.lightingInfo,0,0x8000u);
        modelLightGlob.lightingInfo=nullptr;
        for(int i=0;i<2;++i){
            if(s_backEndData[i].commands!=nullptr){
                VirtualFree(*reinterpret_cast<void **>(s_backEndData[i].commands),0,0x8000u);  // its first field
                *reinterpret_cast<void **>(s_backEndData[i].commands)=nullptr;
            }
        }
        for(int i=0;i<7;++i){
            VirtualFree(store_1427E6A50[i],0,0x8000u);
            store_1427E6A50[i]=nullptr;
        }
        VirtualFree(store_1427E6A88,0,0x8000u);
        store_1427E6A88=nullptr;
        VirtualFree(store_1427E6A90,0,0x8000u);
        store_1427E6A90=nullptr;
        for(unsigned int i=0;i<gfxCfg.maxClientViews;++i){
            VirtualFree(store_14266ADE0[i],0,0x8000u);
            store_14266ADE0[i]=nullptr;
            VirtualFree(store_1427E6A98[i],0,0x8000u);
            store_1427E6A98[i]=nullptr;
        }
    }
    LeaveCriticalSection(&s_criticalSectionDxDevice);
    R_UnregisterCmds();
}
#endif
