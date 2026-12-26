// enhanced/gfx_vk/vk_win32.cpp: the game's side of the Vulkan device layer on Windows
// (enhanced/include/enhanced/gfx_vk/vk_win32.h, docs/vulkan-renderer.md).
#if defined(T6_EXPLICIT) && defined(_WIN32)
#include "enhanced/gfx_vk/vk_win32.h"
#include "enhanced/win_display.h"

#include <stdlib.h>
#include <string.h>

namespace gfx {
namespace {

#ifdef T6_VULKAN
// The surface extension for the window system, the query that takes a fullscreen request, and the plain surface
// extension both build on.
const char *const s_instanceExtensions[] = {
	VK_KHR_SURFACE_EXTENSION_NAME,
	VK_KHR_WIN32_SURFACE_EXTENSION_NAME,
	VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME,
	VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME,  // last: left out where the loader lacks it (without it no HDR surface is listed)
};

bool LoaderHas(PFN_vkGetInstanceProcAddr getInstanceProcAddr, const char *extension)
{
	static VkExtensionProperties listed[64];
	uint32_t count = 64;
	const PFN_vkEnumerateInstanceExtensionProperties list = reinterpret_cast<PFN_vkEnumerateInstanceExtensionProperties>(
		getInstanceProcAddr(nullptr, "vkEnumerateInstanceExtensionProperties"));
	if (list == nullptr || list(nullptr, &count, listed) < 0)
		return false;
	for (uint32_t i = 0; i < count; ++i)
		if (strcmp(listed[i].extensionName, extension) == 0)
			return true;
	return false;
}

VkResult CreateWin32Surface(const Host *host, VkInstance instance, VkSurfaceKHR *surface)
{
	const PFN_vkCreateWin32SurfaceKHR create = reinterpret_cast<PFN_vkCreateWin32SurfaceKHR>(host->getInstanceProcAddr(instance, "vkCreateWin32SurfaceKHR"));
	if (create == nullptr)
		return VK_ERROR_EXTENSION_NOT_PRESENT;
	VkWin32SurfaceCreateInfoKHR info = {};
	info.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
	info.hinstance = GetModuleHandleA(nullptr);
	info.hwnd = static_cast<HWND>(host->window);
	return create(instance, &info, nullptr, surface);
}
#endif

bool ClientSize(const Host *host, uint32_t *width, uint32_t *height)
{
	RECT rect;
	if (!GetClientRect(static_cast<HWND>(host->window), &rect))
		return false;
	*width = static_cast<uint32_t>(rect.right - rect.left);
	*height = static_cast<uint32_t>(rect.bottom - rect.top);
	return true;
}

}  // namespace

#ifdef T6_VULKAN
bool Win32_InitHost(Host *host, HWND window, void (*message)(const char *text))
{
	*host = {};
	host->message = message;
	// the loader every Vulkan driver installs; never a copy shipped beside the game
	const HMODULE loader = LoadLibraryA("vulkan-1.dll");
	if (loader != nullptr)
		host->getInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(reinterpret_cast<void *>(GetProcAddress(loader, "vkGetInstanceProcAddr")));
	if (host->getInstanceProcAddr == nullptr)
	{
		if (message != nullptr)
			message("Vulkan: vulkan-1.dll was not found (a graphics driver with Vulkan support is needed)");
		return false;
	}
	host->instanceExtensions = s_instanceExtensions;
	host->instanceExtensionCount = sizeof(s_instanceExtensions) / sizeof(s_instanceExtensions[0]);
	if (!LoaderHas(host->getInstanceProcAddr, VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME))
		--host->instanceExtensionCount;
	host->createSurface = CreateWin32Surface;
	host->window = window;
	host->windowSize = ClientSize;
	return true;
}

const void *Win32_FullScreenRequest(Win32FullScreenRequest *request, HMONITOR monitor, bool exclusive)
{
	*request = {};
	request->info.sType = VK_STRUCTURE_TYPE_SURFACE_FULL_SCREEN_EXCLUSIVE_INFO_EXT;
	request->info.fullScreenExclusive = exclusive ? VK_FULL_SCREEN_EXCLUSIVE_APPLICATION_CONTROLLED_EXT : VK_FULL_SCREEN_EXCLUSIVE_DISALLOWED_EXT;
	if (exclusive)
	{
		// application-controlled mode has to name the monitor
		request->win32.sType = VK_STRUCTURE_TYPE_SURFACE_FULL_SCREEN_EXCLUSIVE_WIN32_INFO_EXT;
		request->win32.hmonitor = monitor;
		request->info.pNext = &request->win32;
	}
	return &request->info;
}
#endif  // T6_VULKAN

#ifdef T6_D3D12
bool Win32_InitHost(Host *host, HWND window, void (*message)(const char *text))
{
	*host = {};
	host->message = message;
	host->window = window;
	host->windowSize = ClientSize;
	const HMODULE d3d12 = LoadLibraryA("d3d12.dll"), dxgi = LoadLibraryA("dxgi.dll");
	if (d3d12 != nullptr && dxgi != nullptr)
	{
		host->createDevice = reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(reinterpret_cast<void *>(GetProcAddress(d3d12, "D3D12CreateDevice")));
		host->serializeRootSignature = reinterpret_cast<PFN_D3D12_SERIALIZE_ROOT_SIGNATURE>(reinterpret_cast<void *>(GetProcAddress(d3d12, "D3D12SerializeRootSignature")));
		host->getDebugInterface = reinterpret_cast<PFN_D3D12_GET_DEBUG_INTERFACE>(reinterpret_cast<void *>(GetProcAddress(d3d12, "D3D12GetDebugInterface")));
		host->createFactory = reinterpret_cast<CreateDXGIFactory2Function>(reinterpret_cast<void *>(GetProcAddress(dxgi, "CreateDXGIFactory2")));
	}
	if (host->createDevice != nullptr && host->serializeRootSignature != nullptr && host->createFactory != nullptr)
		return true;
	if (message != nullptr)
		message("Direct3D 12: this Windows doesn't have it (Windows 10 or later is needed)");
	return false;
}

const void *Win32_FullScreenRequest(Win32FullScreenRequest *request, HMONITOR monitor, bool exclusive)
{
	*request = {exclusive, monitor};
	return request;
}
#endif  // T6_D3D12

namespace {

WORD s_savedRamp[3 * 256];
bool s_rampSaved;

}  // namespace

bool Win32_SetGammaRamp(HWND window, const WORD ramp[3 * 256])
{
	HDC dc = GetDC(window);
	if (dc == nullptr)
		return false;
	if (!s_rampSaved)
		s_rampSaved = GetDeviceGammaRamp(dc, s_savedRamp) != FALSE;
	const bool set = SetDeviceGammaRamp(dc, const_cast<WORD *>(ramp)) != FALSE;
	ReleaseDC(window, dc);
	return set;
}

void Win32_RestoreGammaRamp(HWND window)
{
	if (!s_rampSaved)
		return;
	HDC dc = GetDC(window);
	if (dc == nullptr)
		return;
	SetDeviceGammaRamp(dc, s_savedRamp);
	ReleaseDC(window, dc);
	s_rampSaved = false;
}

namespace {

char s_modeDevice[32];  // the display whose mode was changed, empty when none
bool s_modeChanged;

}  // namespace

bool Win32_SetDisplayMode(HMONITOR monitor, uint32_t width, uint32_t height, uint32_t refreshHz)
{
	MONITORINFOEXA info = {};
	info.info.cbSize = sizeof(info);
	if (!GetMonitorInfoA(monitor, reinterpret_cast<MONITORINFO *>(&info)))
		return false;
	DEVMODEA mode = {};
	mode.dmSize = sizeof(mode);
	if (!EnumDisplaySettingsA(info.szDevice, ENUM_CURRENT_SETTINGS, &mode))
		return false;
	if (refreshHz == 0)
		refreshHz = mode.dmDisplayFrequency;
	if (mode.dmPelsWidth == width && mode.dmPelsHeight == height && mode.dmDisplayFrequency == refreshHz)
		return true;  // already there
	mode.dmPelsWidth = width;
	mode.dmPelsHeight = height;
	mode.dmDisplayFrequency = refreshHz;
	mode.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;
	if (ChangeDisplaySettingsExA(info.szDevice, &mode, nullptr, CDS_FULLSCREEN, nullptr) != DISP_CHANGE_SUCCESSFUL)
		return false;
	memcpy(s_modeDevice, info.szDevice, sizeof(s_modeDevice));
	s_modeChanged = true;
	return true;
}

bool Win32_SetExclusiveMode(Device *device, HMONITOR monitor, uint32_t width, uint32_t height, uint32_t refreshHz)
{
#ifdef T6_D3D12
	(void)monitor;
	if (!device->exclusiveHeld)
		return true;
	DXGI_MODE_DESC mode = {};
	mode.Width = width;
	mode.Height = height;
	mode.RefreshRate = {refreshHz, 1};  // 0/1: whatever rate the mode has
	mode.Format = device->swapchain.format;
	device->swapchain.resize = true;
	return SUCCEEDED(device->swapchain.handle->ResizeTarget(&mode));
#else
	if (!Win32_SetDisplayMode(monitor, width, height, refreshHz))
		return false;
	MONITORINFO info = {};
	info.cbSize = sizeof(info);
	if (device->exclusiveHeld && GetMonitorInfoA(monitor, &info))
		SetWindowPos(static_cast<HWND>(device->host.window), nullptr, info.rcMonitor.left, info.rcMonitor.top, static_cast<int>(width),
		             static_cast<int>(height), SWP_NOZORDER | SWP_NOACTIVATE);
	return true;
#endif
}

void Win32_RestoreDisplayMode()
{
	if (!s_modeChanged)
		return;
	ChangeDisplaySettingsExA(s_modeDevice, nullptr, nullptr, 0, nullptr);
	s_modeChanged = false;
}

namespace {

// Every mode the monitor's display device lists at 32 bits per pixel, sorted, each once (DisplayModes_SortUnique); the current
// mode alone when it lists none. In memory of its own (VirtualAlloc, freed with ReleaseListed): no limit is put on
// how many Windows lists. Returns the count, 0 (and no memory) when the monitor is gone.
uint32_t ListAll(HMONITOR monitor, Win32DisplayMode **out)
{
	*out = nullptr;
	MONITORINFOEXA info = {};
	info.info.cbSize = sizeof(info);
	if (!GetMonitorInfoA(monitor, reinterpret_cast<MONITORINFO *>(&info)))
		return 0;
	DEVMODEA mode = {};
	mode.dmSize = sizeof(mode);
	uint32_t listed = 0;
	while (EnumDisplaySettingsExA(info.szDevice, listed, &mode, 0))
	{
		++listed;
		mode.dmSize = sizeof(mode);
	}
	const uint32_t room = listed != 0 ? listed : 1;
	Win32DisplayMode *modes = static_cast<Win32DisplayMode *>(
		VirtualAlloc(nullptr, room * sizeof(Win32DisplayMode), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	if (modes == nullptr)
		return 0;
	uint32_t count = 0;
	for (DWORD i = 0; count < room && EnumDisplaySettingsExA(info.szDevice, i, &mode, 0); ++i)
	{
		if (mode.dmBitsPerPel == 32)
			modes[count++] = {mode.dmPelsWidth, mode.dmPelsHeight, mode.dmDisplayFrequency, (mode.dmDisplayFlags & DM_INTERLACED) != 0};
		mode.dmSize = sizeof(mode);
	}
	if (count == 0 && EnumDisplaySettingsExA(info.szDevice, ENUM_CURRENT_SETTINGS, &mode, 0))
		modes[count++] = {mode.dmPelsWidth, mode.dmPelsHeight, mode.dmDisplayFrequency, (mode.dmDisplayFlags & DM_INTERLACED) != 0};
	if (count == 0)
	{
		VirtualFree(modes, 0, MEM_RELEASE);
		return 0;
	}
	*out = modes;
	return DisplayModes_SortUnique(modes, count);
}

void ReleaseListed(Win32DisplayMode *modes)
{
	if (modes != nullptr)
		VirtualFree(modes, 0, MEM_RELEASE);
}

}  // namespace

uint32_t Win32_DisplayModes(HMONITOR monitor, Win32DisplayMode *modes, uint32_t capacity)
{
	if (capacity == 0)
		return 0;
	Win32DisplayMode *all = nullptr;
	const uint32_t count = ListAll(monitor, &all);
	const uint32_t kept = DisplayModes_Select(all, count, modes, capacity);  // B0129
	ReleaseListed(all);
	return kept;
}

uint32_t Win32_RefreshRates(HMONITOR monitor, uint32_t width, uint32_t height, uint32_t *rates, uint32_t capacity)
{
	Win32DisplayMode *all = nullptr;
	const uint32_t count = ListAll(monitor, &all);
	const uint32_t found = DisplayModes_Rates(all, count, width, height, rates, capacity);
	ReleaseListed(all);
	return found;
}

uint32_t Win32_CurrentRefreshRate(HMONITOR monitor)
{
	return Sys_MonitorRefreshRate(monitor);  // enhanced/win32/win_display.cpp (shared with the Direct3D build)
}

bool Win32_NativeSize(HMONITOR monitor, uint32_t *width, uint32_t *height)
{
	return Sys_MonitorNativeSize(monitor, width, height);  // enhanced/win32/win_display.cpp (shared with the Direct3D build)
}

uint32_t Win32_PrimaryAdapter(char *description, size_t size)
{
	DISPLAY_DEVICEA device = {};
	DISPLAY_DEVICEA chosen = {};
	bool found = false;
	device.cb = sizeof(device);
	for (DWORD i = 0; EnumDisplayDevicesA(nullptr, i, &device, 0); ++i)
	{
		const bool primary = (device.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0;
		if (primary || !found)
		{
			chosen = device;
			found = true;
		}
		if (primary)
			break;
		device.cb = sizeof(device);
	}
	if (!found)
		return 0;
	if (size != 0)
	{
		size_t n = 0;
		while (n + 1 < size && n < sizeof(chosen.DeviceString) && chosen.DeviceString[n] != 0)
		{
			description[n] = chosen.DeviceString[n];
			++n;
		}
		description[n] = 0;
	}
	// DeviceID: "PCI\VEN_10DE&DEV_2206&..."
	for (size_t i = 0; i + 8 <= sizeof(chosen.DeviceID) && chosen.DeviceID[i] != 0; ++i)
	{
		const char *id = chosen.DeviceID + i;
		if (id[0] == 'V' && id[1] == 'E' && id[2] == 'N' && id[3] == '_')
		{
			uint32_t vendor = 0;
			for (int k = 4; k < 8; ++k)
			{
				const char c = id[k];
				const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10
				                  : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
				if (digit < 0)
					return 0;
				vendor = vendor * 16 + static_cast<uint32_t>(digit);
			}
			return vendor;
		}
	}
	return 0;
}

}  // namespace gfx
#endif
