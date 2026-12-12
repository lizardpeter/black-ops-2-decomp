// enhanced/gfx_vk/vk_win32.cpp: the game's side of the Vulkan device layer on Windows
// (enhanced/include/enhanced/gfx_vk/vk_win32.h, docs/vulkan-renderer.md).
#if defined(T6_VULKAN) && defined(_WIN32)
#include "enhanced/gfx_vk/vk_win32.h"

#include <string.h>

namespace gfxvk {
namespace {

// The surface extension for the window system, the query that takes a fullscreen request, and the plain surface
// extension both build on.
const char *const s_instanceExtensions[] = {
	VK_KHR_SURFACE_EXTENSION_NAME,
	VK_KHR_WIN32_SURFACE_EXTENSION_NAME,
	VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME,
};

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

bool Win32_SetDisplayMode(HMONITOR monitor, uint32_t width, uint32_t height)
{
	MONITORINFOEXA info = {};
	info.info.cbSize = sizeof(info);
	if (!GetMonitorInfoA(monitor, reinterpret_cast<MONITORINFO *>(&info)))
		return false;
	DEVMODEA mode = {};
	mode.dmSize = sizeof(mode);
	if (!EnumDisplaySettingsA(info.szDevice, ENUM_CURRENT_SETTINGS, &mode))
		return false;
	if (mode.dmPelsWidth == width && mode.dmPelsHeight == height)
		return true;  // already there
	mode.dmPelsWidth = width;
	mode.dmPelsHeight = height;
	mode.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
	if (ChangeDisplaySettingsExA(info.szDevice, &mode, nullptr, CDS_FULLSCREEN, nullptr) != DISP_CHANGE_SUCCESSFUL)
		return false;
	memcpy(s_modeDevice, info.szDevice, sizeof(s_modeDevice));
	s_modeChanged = true;
	return true;
}

void Win32_RestoreDisplayMode()
{
	if (!s_modeChanged)
		return;
	ChangeDisplaySettingsExA(s_modeDevice, nullptr, nullptr, 0, nullptr);
	s_modeChanged = false;
}

}  // namespace gfxvk
#endif
