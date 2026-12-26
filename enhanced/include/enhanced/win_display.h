#pragma once
#include <stdint.h>
#include <windows.h>

// enhanced/win32/win_display.cpp: `monitor`'s native size (Windows' preferred mode for its display); false when Windows
// doesn't report one
bool Sys_MonitorNativeSize(HMONITOR monitor, uint32_t *width, uint32_t *height);

// enhanced/win32/win_display.cpp: the refresh rate `monitor` runs at (Hz), 0 when Windows reports only its default
uint32_t Sys_MonitorRefreshRate(HMONITOR monitor);

// enhanced/win32/win_display.cpp: how bright Windows shows ordinary content on `monitor` while it is in HDR (Settings >
// Display > HDR > SDR content brightness), in nits; 0 when Windows doesn't say
float Sys_MonitorSdrWhite(HMONITOR monitor);
