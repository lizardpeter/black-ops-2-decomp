// enhanced/gfx_vk/win_main.cpp: win32/win_main.cpp's Sys_FindInfo for the Vulkan renderer, without DXGI.
#define T6_SOURCE "win32/win_main.cpp"
#if defined(T6_STORE) && defined(T6_VULKAN)
#include "win32/win_local.h"
#include "enhanced/gfx_vk/vk_win32.h"
#include "enhanced/sys_memory.h"
#include <stdlib.h>
#include <string.h>

extern "C" void exit(int status);
extern int s_cpuCount;              // Store MP 14406FC3C, ZM 14406DCBC (name made up): Sys_GetCpuCount's count
extern double msecPerRawTimerTick;  // Store MP 1421E1B50, ZM 1421DFBD0
const char *Win_LocalizeRef(const char *ref);
void Sys_DetectCpuVendorAndName(char vendor[13], char name[49]);
void Sys_GetPhysicalCpuCount(SysInfo *info);
void Sys_NormalExit();

// 14049AF90, Vulkan: as the faithful Sys_FindInfo (src/win32/win_main_store.cpp), with the memory size of the enhanced
// build's (P0030, enhanced/win32/win_main.cpp) and the video card's name from
// Windows' primary display adapter (EnumDisplayDevicesA's description, gfxvk::Win32_PrimaryAdapter) instead of the
// first DXGI adapter's: the two are the same card where the primary display is on DXGI's first adapter, which is how
// DXGI orders them. Without an adapter it stays "Unknown video card", as the faithful one's does without DXGI.
void Sys_FindInfo()
{
	sys_info.logicalCpuCount = s_cpuCount;
	sys_info.cpuGHz = 1.0 / (msecPerRawTimerTick * 1000000.0);
	SIZE_T totalPhys;
	SIZE_T availVirtual;
	typedef BOOL(WINAPI * GlobalMemoryStatusExFn)(MEMORYSTATUSEX *);
	const HMODULE kernel32 = GetModuleHandleA("kernel32.dll");
	const GlobalMemoryStatusExFn statusEx =
		kernel32 ? reinterpret_cast<GlobalMemoryStatusExFn>(GetProcAddress(kernel32, "GlobalMemoryStatusEx")) : nullptr;
	if (statusEx)
	{
		MEMORYSTATUSEX status;
		status.dwLength = sizeof(status);
		statusEx(&status);
		totalPhys = status.ullTotalPhys;
		availVirtual = status.ullAvailVirtual;
	}
	else
	{
		MEMORYSTATUS status;
		status.dwLength = sizeof(status);
		GlobalMemoryStatus(&status);
		totalPhys = status.dwTotalPhys;
		availVirtual = status.dwAvailVirtual;
	}
	if (availVirtual < 0x8000000)
	{
		const char *title = Win_LocalizeRef("WIN_LOW_MEMORY_TITLE");
		const char *body = Win_LocalizeRef("WIN_LOW_MEMORY_BODY");
		if (MessageBoxA(GetActiveWindow(), body, title, MB_YESNO | MB_ICONWARNING) != IDYES)
		{
			Sys_NormalExit();
			exit(0);
		}
	}
	sys_info.sysMB = Sys_PhysicalMemoryMB(totalPhys);  // no 4 GB cap (P0030, B0125)

	memcpy(sys_info.gpuDescription, "Unknown video card", 19);
	gfxvk::Win32_PrimaryAdapter(sys_info.gpuDescription, sizeof(sys_info.gpuDescription));
	Sys_DetectCpuVendorAndName(sys_info.cpuVendor, sys_info.cpuName);
	Sys_GetPhysicalCpuCount(&sys_info);
	if (sys_info.physicalCpuCount == 1)
		sys_info.configureGHz = 3.0;
	else if (sys_info.physicalCpuCount == 2)
		sys_info.configureGHz = 5.25;
	else
		sys_info.configureGHz = 6.0;
}
#endif
