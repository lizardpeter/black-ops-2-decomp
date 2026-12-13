// win32/win_main.cpp, Store build (t6mp_msstore; ZM shares the source). The server has the same file (win_main.obj).
//
// Sys_FindInfo: what the game knows of the machine (sys_info), read once at start-up, with the server's
// Sys_SystemMemoryMB and Sys_DetectVideoCard (win32/win_configure.cpp) and the end of Sys_SetAutoConfigureGHz inlined.
#define T6_SOURCE "win32/win_main.cpp"
#ifdef T6_STORE
#include "win32/win_local.h"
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

// Store MP 14049AF90, ZM 14049BC00 (CoDMPServer_PC 00798300, win32/win_main.cpp:197).
// - Memory (Sys_SystemMemoryMB, inlined): GlobalMemoryStatusEx where kernel32 has it, else GlobalMemoryStatus. Less than
//   128 MB of address space left asks the player whether to go on (WIN_LOW_MEMORY_*); No ends the game (Sys_NormalExit,
//   exit(0)). The physical memory in MB is rounded up and capped at 4096, as a float: so is any size the float
//   rounding takes past MB * 1048576.
// - The video card (Sys_DetectVideoCard, inlined): "Unknown video card", or the first DXGI adapter's description.
// - The CPU's vendor and name, the physical core count, and the configured GHz by it (Sys_SetAutoConfigureGHz's end):
//   3 for one core, 5.25 for two, 6 for more.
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
	const float total = static_cast<float>(totalPhys);
	float scaled = total * 9.5367431640625e-07f;  // ceil(total / 1048576), inlined
	int mb = static_cast<int>(scaled);
	if (mb != static_cast<int>(0x80000000u) && static_cast<float>(mb) != scaled)
	{
		if (!(scaled < 0.0f))
			mb++;
		scaled = static_cast<float>(mb);
	}
	mb = static_cast<int>(scaled);
	if (!(static_cast<float>(mb) * 1048576.0f >= total) || mb > 0x1000)  // comiss + jc: below, or unordered
		mb = 0x1000;
	sys_info.sysMB = mb;  // B0125: no more than 4096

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
#endif
