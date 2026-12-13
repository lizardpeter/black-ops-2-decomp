// enhanced/include/enhanced/gfx_vk/vk_win32.h: the game's side of the Vulkan device layer on Windows: the loader
// (vulkan-1.dll), the surface for the game's window, and the exclusive fullscreen request for a monitor.
#pragma once
#if defined(T6_VULKAN) && defined(_WIN32)
#include <windows.h>
#include "enhanced/gfx_vk/vk_device.h"
#include <vulkan/vulkan_win32.h>

namespace gfxvk {

// Fills `host` for the game: loads vulkan-1.dll and finds its entry point, names the Win32 surface extensions and
// sets the surface up for `window`. False, with a message, on a machine without a Vulkan loader.
bool Win32_InitHost(Host *host, HWND window, void (*message)(const char *text));

// The fullscreen request for SwapchainDesc::next. `exclusive` asks for application-controlled exclusive fullscreen on
// `monitor` (r_fullscreen 1 on r_monitor's output); otherwise exclusive fullscreen is disallowed, so a borderless
// window covering the screen (r_fullscreen 2) is never promoted to it behind the game's back.
struct Win32FullScreenRequest
{
	VkSurfaceFullScreenExclusiveInfoEXT info;
	VkSurfaceFullScreenExclusiveWin32InfoEXT win32;
};
const void *Win32_FullScreenRequest(Win32FullScreenRequest *request, HMONITOR monitor, bool exclusive);

// The display's gamma ramp (3 x 256 entries, red, green, blue) for the window's monitor, the display's own ramp saved
// the first time; Win32_RestoreGammaRamp puts that back (nothing to do when none was set). False when Windows refuses
// the ramp (it rejects ramps too far from the identity).
bool Win32_SetGammaRamp(HWND window, const WORD ramp[3 * 256]);
void Win32_RestoreGammaRamp(HWND window);

// The monitor's display mode for exclusive fullscreen (what DXGI's SetFullscreenState does with the swap chain's
// buffers' size): `width` x `height` at the monitor's current depth and refresh rate. Win32_RestoreDisplayMode gives
// the monitor its registry mode back (nothing to do when none was set). False when the monitor has no such mode.
bool Win32_SetDisplayMode(HMONITOR monitor, uint32_t width, uint32_t height);
void Win32_RestoreDisplayMode();

// A display mode Windows lists for a monitor, at 32 bits per pixel.
struct Win32DisplayMode
{
	uint32_t width;
	uint32_t height;
	uint32_t refreshHz;  // dmDisplayFrequency: 0 or 1 is the display's default
	bool interlaced;
};

// The monitor's modes (EnumDisplaySettingsExA on its display device), each size, rate and scan once, in Windows' order,
// at most `capacity`; its current mode alone when it lists none. Returns the count (0 when the monitor is gone).
uint32_t Win32_DisplayModes(HMONITOR monitor, Win32DisplayMode *modes, uint32_t capacity);

// The primary display adapter (EnumDisplayDevicesA, the device holding the primary desktop, else the first): its
// description into `description` (at most `size` bytes with the null; left alone when there is no adapter) and its
// PCI vendor id from the DeviceID's VEN_xxxx (0 when there is none or it isn't PCI).
uint32_t Win32_PrimaryAdapter(char *description, size_t size);

}  // namespace gfxvk
#endif
