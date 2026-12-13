// enhanced/win32/win_display.cpp: a monitor's native size and current refresh rate, for both renderers' display modes
// (B0130: r_mode defaults to the native size; B0131: r_displayRefreshRate is the rate). Windows' preferred mode for the display connected to the monitor (QueryDisplayConfig's target preferred mode):
// what the panel is made for, which the desktop can be set away from. Moved here from the Vulkan renderer's
// vk_win32.cpp (P0028) for the Direct3D build's R_PreCreateWindow (P0031). Store build only.
#if defined(T6_STORE) && defined(_WIN32)
#include "enhanced/win_display.h"

bool Sys_MonitorNativeSize(HMONITOR monitor, uint32_t *width, uint32_t *height)
{
	MONITORINFOEXA info = {};
	info.info.cbSize = sizeof(info);
	if (!GetMonitorInfoA(monitor, reinterpret_cast<MONITORINFO *>(&info)))
		return false;
	UINT32 pathCount = 0, modeCount = 0;
	if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != 0 || pathCount == 0)
		return false;
	// one allocation for both arrays (the paths first: 72 bytes each keeps the modes 8-byte aligned)
	const size_t bytes = pathCount * sizeof(DISPLAYCONFIG_PATH_INFO) + modeCount * sizeof(DISPLAYCONFIG_MODE_INFO);
	void *memory = VirtualAlloc(nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (memory == nullptr)
		return false;
	DISPLAYCONFIG_PATH_INFO *paths = static_cast<DISPLAYCONFIG_PATH_INFO *>(memory);
	DISPLAYCONFIG_MODE_INFO *modes = reinterpret_cast<DISPLAYCONFIG_MODE_INFO *>(paths + pathCount);
	bool found = false;
	if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths, &modeCount, modes, nullptr) == 0)
	{
		for (UINT32 i = 0; i < pathCount && !found; ++i)
		{
			// the path whose source is the monitor's display device ("\\.\DISPLAYn")
			DISPLAYCONFIG_SOURCE_DEVICE_NAME source = {};
			source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
			source.header.size = sizeof(source);
			source.header.adapterId = paths[i].sourceInfo.adapterId;
			source.header.id = paths[i].sourceInfo.id;
			if (DisplayConfigGetDeviceInfo(&source.header) != 0)
				continue;
			size_t c = 0;
			while (c < 32 && info.szDevice[c] != 0 && source.viewGdiDeviceName[c] == static_cast<WCHAR>(static_cast<unsigned char>(info.szDevice[c])))
				++c;
			if (c == 32 || info.szDevice[c] != 0 || source.viewGdiDeviceName[c] != 0)
				continue;
			DISPLAYCONFIG_TARGET_PREFERRED_MODE preferred = {};
			preferred.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_PREFERRED_MODE;
			preferred.header.size = sizeof(preferred);
			preferred.header.adapterId = paths[i].targetInfo.adapterId;
			preferred.header.id = paths[i].targetInfo.id;
			if (DisplayConfigGetDeviceInfo(&preferred.header) == 0 && preferred.width != 0 && preferred.height != 0)
			{
				*width = preferred.width;
				*height = preferred.height;
				found = true;
			}
		}
	}
	VirtualFree(memory, 0, MEM_RELEASE);
	return found;
}

// The rate `monitor` is running at (EnumDisplaySettings' current mode), 0 when Windows gives only its default (0 or 1).
uint32_t Sys_MonitorRefreshRate(HMONITOR monitor)
{
	MONITORINFOEXA info = {};
	info.info.cbSize = sizeof(info);
	if (!GetMonitorInfoA(monitor, reinterpret_cast<MONITORINFO *>(&info)))
		return 0;
	DEVMODEA mode = {};
	mode.dmSize = sizeof(mode);
	if (!EnumDisplaySettingsA(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) || mode.dmDisplayFrequency <= 1)
		return 0;
	return mode.dmDisplayFrequency;
}
#endif
