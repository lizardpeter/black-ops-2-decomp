#pragma once
#define WINAPI __attribute__((ms_abi))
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
enum DXGI_FORMAT { DXGI_FORMAT_UNKNOWN = 0, DXGI_FORMAT_R8_UNORM = 61 };
struct GUID { unsigned int Data1; unsigned short Data2; unsigned short Data3; unsigned char Data4[8]; };
using IID = GUID;
struct DXGI_OUTPUT_DESC {
    wchar_t DeviceName[32];
    RECT DesktopCoordinates;
    BOOL AttachedToDesktop;
    int Rotation;
    HMONITOR Monitor;
};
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
