#pragma once
#define WINAPI __attribute__((ms_abi))
#define __cdecl __attribute__((ms_abi))  // x64 Windows has one calling convention
#define T6_COM_CALL(obj,slot,type,...) (((type)((*(void ***)(obj))[slot]))((obj), ##__VA_ARGS__))
using HRESULT=int;
using BOOL=int;
using UINT=unsigned int;
using DWORD=unsigned long;
using LONG=long;
using HANDLE=void *;
#define FALSE 0
#define TRUE 1
#define INFINITE 0xFFFFFFFFu
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Buffer;
struct ID3D11SamplerState;
struct ID3D11Texture2D;
struct ID3D11Query;
struct ID3D11View;
struct ID3D11Resource;
struct IDXGISwapChain;
struct IDXGIOutput;
struct IDXGIAdapter1;
struct IDXGIDevice1;
struct HWND__;
using HWND = HWND__ *;
struct HINSTANCE__;
using HINSTANCE = HINSTANCE__ *;
struct HMONITOR__;
using HMONITOR = HMONITOR__ *;
struct RECT { LONG left, top, right, bottom; };
struct MONITORINFO { DWORD cbSize; RECT rcMonitor; RECT rcWork; DWORD dwFlags; };
enum DXGI_FORMAT { DXGI_FORMAT_UNKNOWN = 0, DXGI_FORMAT_R8G8B8A8_UNORM = 28, DXGI_FORMAT_R8_UNORM = 61 };
struct GUID { unsigned int Data1; unsigned short Data2; unsigned short Data3; unsigned char Data4[8]; };
using IID = GUID;
struct DXGI_OUTPUT_DESC {
    wchar_t DeviceName[32];
    RECT DesktopCoordinates;
    BOOL AttachedToDesktop;
    int Rotation;
    HMONITOR Monitor;
};
struct DXGI_RATIONAL { UINT Numerator; UINT Denominator; };
struct DXGI_MODE_DESC {
    UINT Width;
    UINT Height;
    DXGI_RATIONAL RefreshRate;
    DXGI_FORMAT Format;
    int ScanlineOrdering;
    int Scaling;
};
// R_PreCreateWindow's device and display-mode listing (gfx_d3d/r_init_store.cpp): DXGI and D3D11 as the Windows SDK
// declares them, with the SDK's vtable slots and Win32's 32-bit DWORD and 16-bit WCHAR (not Linux's 64-bit unsigned
// long and 32-bit wchar_t)
struct IDXGIFactory1;
struct DXGI_ADAPTER_DESC {
    char16_t Description[128];
    UINT VendorId, DeviceId, SubSysId, Revision;
    __SIZE_TYPE__ DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory;
    struct { unsigned int LowPart; int HighPart; } AdapterLuid;
};
static_assert(sizeof(DXGI_ADAPTER_DESC) == 0x130, "DXGI_ADAPTER_DESC (x64)");
static_assert(sizeof(DXGI_MODE_DESC) == 0x1C, "DXGI_MODE_DESC");
enum D3D_DRIVER_TYPE { D3D_DRIVER_TYPE_UNKNOWN = 0 };
enum D3D_FEATURE_LEVEL { D3D_FEATURE_LEVEL_10_0 = 0xA000, D3D_FEATURE_LEVEL_10_1 = 0xA100, D3D_FEATURE_LEVEL_11_0 = 0xB000 };
#define D3D11_SDK_VERSION 7
#define DXGI_ENUM_MODES_SCALING 2u
#define DXGI_ERROR_NOT_FOUND static_cast<HRESULT>(0x887A0002u)
#define DXGI_ERROR_MORE_DATA static_cast<HRESULT>(0x887A0003u)
#define DXGI_ERROR_NOT_CURRENTLY_AVAILABLE static_cast<HRESULT>(0x887A0022u)
extern "C" HRESULT WINAPI CreateDXGIFactory1(const IID *riid,void **factory);
extern "C" HRESULT WINAPI D3D11CreateDevice(IDXGIAdapter1 *adapter,D3D_DRIVER_TYPE driverType,void *software,UINT flags,
                                            const D3D_FEATURE_LEVEL *featureLevels,UINT featureLevelCount,UINT sdkVersion,
                                            ID3D11Device **device,D3D_FEATURE_LEVEL *featureLevel,
                                            ID3D11DeviceContext **immediateContext);
inline HRESULT IDXGIFactory1_EnumAdapters1(IDXGIFactory1 *f,UINT i,IDXGIAdapter1 **a)
    {return T6_COM_CALL(f,12,HRESULT(WINAPI *)(IDXGIFactory1 *,UINT,IDXGIAdapter1 **),i,a);}
inline HRESULT IDXGIAdapter_EnumOutputs(IDXGIAdapter1 *a,UINT i,IDXGIOutput **o)
    {return T6_COM_CALL(a,7,HRESULT(WINAPI *)(IDXGIAdapter1 *,UINT,IDXGIOutput **),i,o);}
inline HRESULT IDXGIAdapter_GetDesc(IDXGIAdapter1 *a,DXGI_ADAPTER_DESC *d)
    {return T6_COM_CALL(a,8,HRESULT(WINAPI *)(IDXGIAdapter1 *,DXGI_ADAPTER_DESC *),d);}
inline HRESULT IDXGIOutput_GetDesc(IDXGIOutput *o,DXGI_OUTPUT_DESC *d)
    {return T6_COM_CALL(o,7,HRESULT(WINAPI *)(IDXGIOutput *,DXGI_OUTPUT_DESC *),d);}
inline HRESULT IDXGIOutput_GetDisplayModeList(IDXGIOutput *o,DXGI_FORMAT f,UINT flags,UINT *n,DXGI_MODE_DESC *m)
    {return T6_COM_CALL(o,8,HRESULT(WINAPI *)(IDXGIOutput *,DXGI_FORMAT,UINT,UINT *,DXGI_MODE_DESC *),f,flags,n,m);}
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SM_REMOTESESSION 0x1000
#define ENUM_CURRENT_SETTINGS 0xFFFFFFFFu
struct DEVMODEA {
    char dmDeviceName[32];
    unsigned short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra;
    unsigned int dmFields;
    unsigned char dmPosition[16];  // the printer fields or dmPosition, dmDisplayOrientation and dmDisplayFixedOutput
    short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
    char dmFormName[32];
    unsigned short dmLogPixels;
    unsigned int dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
    unsigned int dmICMMethod, dmICMIntent, dmMediaType, dmDitherType, dmReserved1, dmReserved2, dmPanningWidth,
                 dmPanningHeight;
};
static_assert(sizeof(DEVMODEA) == 156 && __builtin_offsetof(DEVMODEA, dmPelsWidth) == 108, "DEVMODEA");
extern "C" BOOL WINAPI EnumDisplaySettingsA(const char *deviceName,unsigned int modeNum,DEVMODEA *devMode);
struct D3D11_MAPPED_SUBRESOURCE {void *pData;unsigned RowPitch,DepthPitch;};
#define D3D11_MAP_WRITE_DISCARD 4
// State descriptions (D3D11_BLEND_DESC, D3D11_DEPTH_STENCIL_DESC, D3D11_RASTERIZER_DESC, D3D11_SAMPLER_DESC), with
// their enums as plain integers.
typedef struct D3D11_RENDER_TARGET_BLEND_DESC
{
    int BlendEnable;
    unsigned SrcBlend, DestBlend, BlendOp;
    unsigned SrcBlendAlpha, DestBlendAlpha, BlendOpAlpha;
    unsigned char RenderTargetWriteMask;
} D3D11_RENDER_TARGET_BLEND_DESC;
typedef struct D3D11_BLEND_DESC
{
    int AlphaToCoverageEnable;
    int IndependentBlendEnable;
    D3D11_RENDER_TARGET_BLEND_DESC RenderTarget[8];
} D3D11_BLEND_DESC;
typedef struct D3D11_DEPTH_STENCILOP_DESC
{
    unsigned StencilFailOp, StencilDepthFailOp, StencilPassOp, StencilFunc;
} D3D11_DEPTH_STENCILOP_DESC;
typedef struct D3D11_DEPTH_STENCIL_DESC
{
    int DepthEnable;
    unsigned DepthWriteMask;
    unsigned DepthFunc;
    int StencilEnable;
    unsigned char StencilReadMask, StencilWriteMask;
    D3D11_DEPTH_STENCILOP_DESC FrontFace, BackFace;
} D3D11_DEPTH_STENCIL_DESC;
typedef struct D3D11_RASTERIZER_DESC
{
    unsigned FillMode, CullMode;
    int FrontCounterClockwise;
    int DepthBias;
    float DepthBiasClamp, SlopeScaledDepthBias;
    int DepthClipEnable, ScissorEnable, MultisampleEnable, AntialiasedLineEnable;
} D3D11_RASTERIZER_DESC;
typedef struct D3D11_SAMPLER_DESC
{
    unsigned Filter, AddressU, AddressV, AddressW;
    float MipLODBias;
    unsigned MaxAnisotropy, ComparisonFunc;
    float BorderColor[4];
    float MinLOD, MaxLOD;
} D3D11_SAMPLER_DESC;
static_assert(sizeof(D3D11_BLEND_DESC) == 0x108 && sizeof(D3D11_DEPTH_STENCIL_DESC) == 0x34 &&
              sizeof(D3D11_RASTERIZER_DESC) == 0x28 && sizeof(D3D11_SAMPLER_DESC) == 0x34, "D3D11 state descriptions");
#define D3D11_MAP_WRITE_NO_OVERWRITE 5
struct GfxWindowParms
{
    HWND hwnd;
    int hz;
    bool fullscreen;
    int x;
    int y;
    int sceneWidth;
    int sceneHeight;
    int displayWidth;
    int displayHeight;
};
struct GfxWindowTarget
{
    HWND hwnd;
    IDXGISwapChain *swapChain;
    ID3D11View *view;
    int width;
    int height;
};
extern ID3D11Device *device;
extern ID3D11DeviceContext *context;
extern ID3D11Buffer *constBuffer[4];
extern bool adapterNativeIsValid;
extern int adapterNativeWidth;
extern int adapterNativeHeight;
extern int adapterFullscreenWidth;
extern int adapterFullscreenHeight;
extern bool nvInitialized;
extern void *nvStereoHandle;
struct TxaaCtxDX { unsigned char opaque[0x400]; };  // as include/gfx_d3d/r_dx.h
extern TxaaCtxDX txaaCtx;
extern bool vidRestart;
extern int lastMaterialWarmed;
extern const char *resolutionNameTable[513];
// the display modes of up to 8 outputs, 512 each, with their r_mode strings (include/gfx_d3d/r_dx.h's types)
extern unsigned long vendorId;
extern int adapterIndex;
extern unsigned int monitorCount;
extern unsigned int displayModeCount[8];
extern DXGI_MODE_DESC displayModes[8][512];
extern char modeText[10240];
extern const char *monitorResolutionNameTable[8][513];
extern char monitorModeText[81920];
extern ID3D11Query *fencePool[8];
extern unsigned int nextFence;
extern int targetWindowIndex;
extern int windowCount;
extern GfxWindowTarget windows[1];
extern IDXGISwapChain *swapChain;
extern ID3D11Texture2D *backBuffer;
extern ID3D11Query *flushGpuQuery;
struct DxCmdBuf {
    int isInUse[33];
    ID3D11DeviceContext *context[33];
    void *list[33];
};
extern DxCmdBuf cmdBuf[4];
extern unsigned int multiSampleType;
extern unsigned int multiSampleQuality;
extern int gpuCount;
extern bool nvStereoActivated;
extern unsigned short sunShadowPartition;
extern unsigned short spotShadowPartition;
#include "gfx_d3d/r_vidconfig.h"
extern vidConfig_t vidConfig;
struct CRITICAL_SECTION { void *opaque[5]; };
inline void EnterCriticalSection(CRITICAL_SECTION *) {}
inline void LeaveCriticalSection(CRITICAL_SECTION *) {}
#define DX(name) (::name)
inline unsigned IUnknown_Release(void *obj){return T6_COM_CALL(obj,2,unsigned(WINAPI *)(void *));}
inline void ID3D11View_GetResource(ID3D11View *view,ID3D11Resource **res){T6_COM_CALL(view,7,void(WINAPI *)(ID3D11View *,ID3D11Resource **),res);}
int VirtualFree(void *,__SIZE_TYPE__,unsigned);
int GetSystemMetrics(int);
void Sleep(DWORD);
BOOL GetMonitorInfoA(HMONITOR,MONITORINFO *);
HWND GetDesktopWindow();
HWND CreateWindowExA(DWORD,const char *,const char *,DWORD,int,int,int,int,HWND,HANDLE,HINSTANCE,void *);
BOOL DestroyWindow(HWND);
BOOL SetEvent(HANDLE);
HANDLE CreateEventA(void *,BOOL,BOOL,const char *);
BOOL ResetEvent(HANDLE);
BOOL IsWindow(HWND);
DWORD WaitForSingleObject(HANDLE,DWORD);
typedef struct D3D11_INPUT_ELEMENT_DESC
{
    const char *SemanticName;
    unsigned SemanticIndex;
    unsigned Format;
    unsigned InputSlot;
    unsigned AlignedByteOffset;
    unsigned InputSlotClass;
    unsigned InstanceDataStepRate;
} D3D11_INPUT_ELEMENT_DESC;
static_assert(sizeof(D3D11_INPUT_ELEMENT_DESC) == 0x20, "D3D11_INPUT_ELEMENT_DESC");
typedef struct D3D11_RECT
{
    int left, top, right, bottom;
} D3D11_RECT;

struct GfxGlobals {
    bool startedRenderThread;
    bool isMultiplayer;
    bool isZombie;
    volatile int endFrameFence;
    bool isRenderingRemoteUpdate;
    volatile int screenUpdateNotify;
    volatile int remoteScreenUpdateNesting;
    volatile int remoteScreenUpdateInGame;
    volatile int remoteScreenUpdateLUI;
    unsigned char remoteScreenLastSceneResolveTarget;
    int backEndFrameCount;
    unsigned char frameBuffer;
};
extern GfxGlobals r_glob;

// Host replay uses the vector layouts from universal/q_shared.h without its engine dependencies.
union vec2_t
{
	float v[2];
	struct
	{
		float x;
		float y;
	};
};

union vec3_t
{
	struct
	{
		float x;
		float y;
		float z;
	};
	float v[3];

	float &operator[](int i) { return v[i]; }
	const float &operator[](int i) const { return v[i]; }
};

union vec4_t
{
	float v[4];
	struct
	{
		float x;
		float y;
		float z;
		float w;
	};
	struct
	{
		float r;
		float g;
		float b;
		float a;
	};
};
static_assert(sizeof(vec2_t) == 8 && sizeof(vec3_t) == 12 && sizeof(vec4_t) == 16, "Store vectors");
