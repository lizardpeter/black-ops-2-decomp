// enhanced/include/enhanced/gfx_vk/vk_win32.h: the game's side of the Vulkan device layer on Windows: the loader
// (vulkan-1.dll), the surface for the game's window, and the exclusive fullscreen request for a monitor.
#pragma once
#if defined(T6_EXPLICIT) && defined(_WIN32)
#include <windows.h>
#include "enhanced/gfx_vk/vk_device.h"
#include "enhanced/gfx_vk/vk_display_modes.h"
#ifdef T6_VULKAN
#include <vulkan/vulkan_win32.h>
#endif

namespace gfx {

// Fills `host` for the game: loads vulkan-1.dll and finds its entry point, names the Win32 surface extensions and
// sets the surface up for `window`. False, with a message, on a machine without a Vulkan loader.
bool Win32_InitHost(Host *host, HWND window, void (*message)(const char *text));

// The fullscreen request for SwapchainDesc::next. `exclusive` asks for application-controlled exclusive fullscreen on
// `monitor` (r_fullscreen 1 on r_monitor's output); otherwise exclusive fullscreen is disallowed, so a borderless
// window covering the screen (r_fullscreen 2) is never promoted to it behind the game's back.
#ifdef T6_VULKAN
struct Win32FullScreenRequest
{
	VkSurfaceFullScreenExclusiveInfoEXT info;
	VkSurfaceFullScreenExclusiveWin32InfoEXT win32;
};
#else
using Win32FullScreenRequest = FullScreenRequest;
#endif
const void *Win32_FullScreenRequest(Win32FullScreenRequest *request, HMONITOR monitor, bool exclusive);

// The display's gamma ramp (3 x 256 entries, red, green, blue) for the window's monitor, the display's own ramp saved
// the first time; Win32_RestoreGammaRamp puts that back (nothing to do when none was set). False when Windows refuses
// the ramp (it rejects ramps too far from the identity).
bool Win32_SetGammaRamp(HWND window, const WORD ramp[3 * 256]);
void Win32_RestoreGammaRamp(HWND window);

// The monitor's display mode for exclusive fullscreen (what DXGI's SetFullscreenState does with the swap chain's
// buffers' size): `width` x `height` at the monitor's current depth and `refreshHz` (0: the current mode's rate).
// Win32_RestoreDisplayMode gives the monitor its registry mode back (nothing to do when none was set). False when the
// monitor has no such mode.
bool Win32_SetDisplayMode(HMONITOR monitor, uint32_t width, uint32_t height, uint32_t refreshHz);
void Win32_RestoreDisplayMode();

// The display's mode in exclusive fullscreen, and the game's window over all of it (IDXGISwapChain::ResizeTarget): the
// engine learns the new size from the window's size message, and drew on at the old one without it (B0411). In Direct3D
// 12 this is ResizeTarget itself, which does nothing until the display is held: DXGI keeps the mode of a display it holds,
// and puts back one it didn't set.
bool Win32_SetExclusiveMode(Device *device, HMONITOR monitor, uint32_t width, uint32_t height, uint32_t refreshHz);

// The refresh rate the monitor is running at now (its current mode's), 0 when Windows doesn't say.
uint32_t Win32_CurrentRefreshRate(HMONITOR monitor);

// The monitor's native size: the preferred mode its EDID gives (QueryDisplayConfig's target for the monitor's display
// device, DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_PREFERRED_MODE). False when Windows doesn't report one (the caller
// takes the desktop's size).
bool Win32_NativeSize(HMONITOR monitor, uint32_t *width, uint32_t *height);


// The monitor's modes (EnumDisplaySettingsExA on its display device), each size, rate and scan once, sorted by width,
// height and refresh rate; its current mode alone when it lists none. Returns the count (0 when the monitor is gone).
// Every mode Windows lists is read before any is dropped: when there are more than `capacity`, every size keeps its
// highest refresh rate first, then its next highest, and so on (the original cut Windows' list at 512 before sorting,
// which on a monitor with many sizes and rates dropped the largest sizes, its native one included: B0129).
uint32_t Win32_DisplayModes(HMONITOR monitor, Win32DisplayMode *modes, uint32_t capacity);

// The refresh rates the monitor lists at `width` x `height` (progressive, 32 bits per pixel), highest first, at most
// `capacity`. Returns the count.
uint32_t Win32_RefreshRates(HMONITOR monitor, uint32_t width, uint32_t height, uint32_t *rates, uint32_t capacity);

// The primary display adapter (EnumDisplayDevicesA, the device holding the primary desktop, else the first): its
// description into `description` (at most `size` bytes with the null; left alone when there is no adapter) and its
// PCI vendor id from the DeviceID's VEN_xxxx (0 when there is none or it isn't PCI).
uint32_t Win32_PrimaryAdapter(char *description, size_t size);

}  // namespace gfx
#endif
