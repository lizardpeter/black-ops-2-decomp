// <dxgi.h>: the parts the reconstruction uses (swap chain and output descriptions), as the Windows SDK lays them out.
#pragma once

#include <windows.h>

#ifdef T6_D3D12  // the Direct3D 12 build has the SDK's own
#include <dxgicommon.h>
#include <dxgiformat.h>
#else
typedef enum DXGI_FORMAT
{
	DXGI_FORMAT_UNKNOWN = 0,
	DXGI_FORMAT_R8G8B8A8_UNORM = 28,
} DXGI_FORMAT;
#endif

typedef enum DXGI_SWAP_EFFECT
{
	DXGI_SWAP_EFFECT_DISCARD = 0,
	DXGI_SWAP_EFFECT_SEQUENTIAL = 1,
	DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL = 3,
	DXGI_SWAP_EFFECT_FLIP_DISCARD = 4,
} DXGI_SWAP_EFFECT;

#ifndef T6_D3D12
typedef struct DXGI_RATIONAL
{
	UINT Numerator;
	UINT Denominator;
} DXGI_RATIONAL;
#endif

typedef struct DXGI_MODE_DESC
{
	UINT Width;
	UINT Height;
	DXGI_RATIONAL RefreshRate;
	DXGI_FORMAT Format;
	UINT ScanlineOrdering;
	UINT Scaling;
} DXGI_MODE_DESC;

// IDXGIOutput::GetDisplayModeList: the flag for modes the output scales to, and the errors it returns
#define DXGI_ENUM_MODES_SCALING 2
#define DXGI_ERROR_NOT_FOUND ((HRESULT)0x887A0002L)
#define DXGI_ERROR_MORE_DATA ((HRESULT)0x887A0003L)
#define DXGI_ERROR_NOT_CURRENTLY_AVAILABLE ((HRESULT)0x887A0022L)

// DXGI_ADAPTER_DESC (0x130 bytes): the adapter's name, then its PCI identity and memory sizes
typedef struct DXGI_ADAPTER_DESC
{
	WCHAR Description[128];
	UINT VendorId;
	UINT DeviceId;
	UINT SubSysId;
	UINT Revision;
	SIZE_T DedicatedVideoMemory;
	SIZE_T DedicatedSystemMemory;
	SIZE_T SharedSystemMemory;
	LUID AdapterLuid;
} DXGI_ADAPTER_DESC;

#ifndef T6_D3D12
typedef struct DXGI_SAMPLE_DESC
{
	UINT Count;
	UINT Quality;
} DXGI_SAMPLE_DESC;
#endif

typedef struct DXGI_SWAP_CHAIN_DESC
{
	DXGI_MODE_DESC BufferDesc;
	DXGI_SAMPLE_DESC SampleDesc;
	UINT BufferUsage;
	UINT BufferCount;
	HWND OutputWindow;
	BOOL Windowed;
	DXGI_SWAP_EFFECT SwapEffect;
	UINT Flags;
} DXGI_SWAP_CHAIN_DESC;

typedef struct DXGI_OUTPUT_DESC
{
	wchar_t DeviceName[32];
	RECT DesktopCoordinates;
	BOOL AttachedToDesktop;
	UINT Rotation;  // DXGI_MODE_ROTATION
	HMONITOR Monitor;
} DXGI_OUTPUT_DESC;

#define DXGI_USAGE_RENDER_TARGET_OUTPUT 0x00000020UL
#define DXGI_MWA_NO_WINDOW_CHANGES 1
#define DXGI_MWA_NO_ALT_ENTER 2
#define DXGI_MWA_NO_PRINT_SCREEN 4
#define DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH 2
#define DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT 64
#define DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING 2048
