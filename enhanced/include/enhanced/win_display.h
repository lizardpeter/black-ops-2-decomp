#pragma once
#include <stdint.h>
#include <windows.h>

// enhanced/win32/win_display.cpp: `monitor`'s native size (Windows' preferred mode for its display); false when Windows
// doesn't report one
bool Sys_MonitorNativeSize(HMONITOR monitor, uint32_t *width, uint32_t *height);
