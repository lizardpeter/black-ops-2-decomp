// enhanced/win32/win_main.cpp: the machine's memory size without the 4 GB cap (P0030; B0125).
//
// The original's Sys_FindInfo (src/win32/win_main_store.cpp) rounds the physical memory up to whole MB through a float
// and caps it at 4096, so any machine with more than 4 GB reads as 4 GB (sys_info.sysMB, and the sys_sysMB dvar
// 14049B260 copies it into, whose range is all of int). Here the size is rounded up in 64-bit integers and only kept
// within int. Everything else is the original's.
// Store build only. The Vulkan build's Sys_FindInfo (enhanced/gfx_vk/win_main.cpp) uses the same size.
#define T6_SOURCE "win32/win_main.cpp"
#ifdef T6_STORE
#include "enhanced/sys_memory.h"
#include "win32/win_local.h"

int Sys_PhysicalMemoryMB(unsigned long long totalPhys)
{
	// rounded up, as the original's (divided first: a size near 2^64 must not wrap)
	const unsigned long long mb = totalPhys / 0x100000 + (totalPhys % 0x100000 != 0);
	return mb > 0x7FFFFFFF ? 0x7FFFFFFF : static_cast<int>(mb);
}

#ifndef T6_EXPLICIT  // the Vulkan renderer's Sys_FindInfo names the card without DXGI (enhanced/gfx_vk/win_main.cpp)
#include <dxgi.h>
#include <d3d11.h>
#include <stdlib.h>
#include <string.h>

extern "C" const IID IID_IDXGIFactory1;  // dxguid
extern "C" void exit(int status);
extern int s_cpuCount;                // Store MP 14406FC3C, ZM 14406DCBC (name made up): Sys_GetCpuCount's count
extern double msecPerRawTimerTick;    // Store MP 1421E1B50, ZM 1421DFBD0
const char *Win_LocalizeRef(const char *ref);
void Sys_DetectCpuVendorAndName(char vendor[13], char name[49]);
void Sys_GetPhysicalCpuCount(SysInfo *info);
void Sys_NormalExit();

// src: Store MP 14049AF90, ZM 14049BC00 Sys_FindInfo. Enhanced: sys_info.sysMB is Sys_PhysicalMemoryMB's (B0125).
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
	sys_info.sysMB = Sys_PhysicalMemoryMB(totalPhys);

	memcpy(sys_info.gpuDescription, "Unknown video card", 19);
	IDXGIFactory1 *factory;
	if (CreateDXGIFactory1(&IID_IDXGIFactory1, reinterpret_cast<void **>(&factory)) >= 0)
	{
		IDXGIAdapter1 *adapter;
		if (IDXGIFactory1_EnumAdapters1(factory, 0, &adapter) >= 0)
		{
			DXGI_ADAPTER_DESC desc;
			IDXGIAdapter_GetDesc(adapter, &desc);
			wcstombs(sys_info.gpuDescription, desc.Description, 0x200);
			IUnknown_Release(adapter);
		}
		IUnknown_Release(factory);
	}
	Sys_DetectCpuVendorAndName(sys_info.cpuVendor, sys_info.cpuName);
	Sys_GetPhysicalCpuCount(&sys_info);
	if (sys_info.physicalCpuCount == 1)
		sys_info.configureGHz = 3.0;
	else if (sys_info.physicalCpuCount == 2)
		sys_info.configureGHz = 5.25;
	else
		sys_info.configureGHz = 6.0;
}
#endif  // !T6_EXPLICIT
#endif
