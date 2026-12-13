// gfx_d3d/r_dx.h: the renderer's D3D state, as far as reconstructed code reads it.
#pragma once

#include <d3d11.h>

// The window the renderer draws to (0x24 bytes on the server; x64: 0x28).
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
static_assert(sizeof(void *) != 8 || __builtin_offsetof(GfxWindowParms, displayWidth) == 0x20, "GfxWindowParms");

// A window with its swap chain (0x14 bytes on the server, 0x20 on x64).
struct GfxWindowTarget
{
	HWND hwnd;
	IDXGISwapChain *swapChain;
	ID3D11View *view;
	int width;
	int height;
};

// The D3D globals (0x37B80 bytes on the server: the PDB's larger DxGlobals, with the 512-entry display-mode tables;
// pdb/types.h has the smaller one, see pdb/type-variants.txt); only what reconstructed code reads, at the server's
// offsets (x86) and the Store revision's (x64). The Store's dx is at 1427F1D80: the fields up to nvStereoHandle where an
// x64 layout puts them; txaaCtx at +0x80 (64-byte aligned there), so adapterIndex at +0x480 and needsShaderWarming
// at +0x488; the block from resolutionCallback to swapChain at +0x3C7B0 ..., with the server's spacing inside it.
typedef GfxWindowTarget GfxWindowTargets[1];
typedef ID3D11Buffer *GfxConstBuffers[4];
typedef const char *GfxResolutionNameTable[513];
// The display modes of up to 8 outputs, 512 each (the server's larger DxGlobals), with their r_mode strings
typedef unsigned int GfxDisplayModeCounts[8];
typedef DXGI_MODE_DESC GfxDisplayModes[8][512];
typedef char GfxModeText[10240];
typedef GfxResolutionNameTable GfxMonitorResolutionNameTables[8];
typedef char GfxMonitorModeText[81920];
struct ID3D11Query;
typedef ID3D11Query *GfxFencePool[8];
struct DxCmdBuf
{
	int isInUse[33];
	ID3D11DeviceContext *context[33];
	void *list[33];
};
static_assert(sizeof(void *) != 8 || __builtin_offsetof(DxCmdBuf, context) == 0x88, "DxCmdBuf context");
static_assert(sizeof(void *) != 8 || __builtin_offsetof(DxCmdBuf, list) == 0x190, "DxCmdBuf list");
static_assert(sizeof(void *) != 8 || sizeof(DxCmdBuf) == 0x298, "DxCmdBuf");
typedef DxCmdBuf GfxDxCmdBufs[4];
struct TxaaCtxDX { unsigned char opaque[0x400]; };  // NVIDIA TXAA's context (TxaaOpenDX fills it)
typedef void (*GfxResolutionCallback)(bool);
#define T6_DX_FIELD(type, name, x86, x64) \
	struct { unsigned char pad[sizeof(void *) == 8 ? (x64) : (x86)]; type value; } name
struct ID3D11Texture2D;
struct ID3D11Query;
struct DxGlobals
{
	union
	{
	T6_DX_FIELD(ID3D11Device *, device, 0x4, 0x8);
	T6_DX_FIELD(ID3D11DeviceContext *, context, 0x8, 0x10);
	T6_DX_FIELD(GfxConstBuffers, constBuffer, 0xC, 0x18);
	T6_DX_FIELD(unsigned long, vendorId, 0x1C, 0x38);
	T6_DX_FIELD(bool, adapterNativeIsValid, 0x20, 0x3C);
	T6_DX_FIELD(int, adapterNativeWidth, 0x24, 0x40);
	T6_DX_FIELD(int, adapterNativeHeight, 0x28, 0x44);
	T6_DX_FIELD(int, adapterFullscreenWidth, 0x2C, 0x48);
	T6_DX_FIELD(int, adapterFullscreenHeight, 0x30, 0x4C);
	T6_DX_FIELD(bool, nvInitialized, 0x34, 0x50);
	T6_DX_FIELD(bool, nvStereoActivated, 0x35, 0x51);
	T6_DX_FIELD(void *, nvStereoHandle, 0x38, 0x58);
	T6_DX_FIELD(TxaaCtxDX, txaaCtx, 0x40, 0x80);
	T6_DX_FIELD(int, adapterIndex, 0x440, 0x480);
	T6_DX_FIELD(bool, vidRestart, 0x444, 0x484);
	T6_DX_FIELD(bool, needResizeBuffers, 0x445, 0x485);
	T6_DX_FIELD(bool, doResizeBuffers, 0x446, 0x486);
	T6_DX_FIELD(bool, ignoreResize, 0x447, 0x487);
	T6_DX_FIELD(bool, needsShaderWarming, 0x448, 0x488);
	T6_DX_FIELD(int, lastMaterialWarmed, 0x44C, 0x48C);
	T6_DX_FIELD(GfxDxCmdBufs, cmdBuf, 0x454, 0x498);
	T6_DX_FIELD(unsigned int, monitorCount, 0xA84, 0xEF8);
	T6_DX_FIELD(GfxDisplayModeCounts, displayModeCount, 0xA88, 0xEFC);
	T6_DX_FIELD(GfxDisplayModes, displayModes, 0xAA8, 0xF1C);
	T6_DX_FIELD(GfxResolutionNameTable, resolutionNameTable, 0x1CAA8, 0x1CF20);
	T6_DX_FIELD(GfxModeText, modeText, 0x1D2AC, 0x1DF28);
	T6_DX_FIELD(GfxMonitorResolutionNameTables, monitorResolutionNameTable, 0x1FAAC, 0x20728);
	T6_DX_FIELD(GfxMonitorModeText, monitorModeText, 0x23ACC, 0x28768);
	T6_DX_FIELD(GfxFencePool, fencePool, 0x37ACC, 0x3C768);
	T6_DX_FIELD(unsigned int, nextFence, 0x37AEC, 0x3C7A8);
	T6_DX_FIELD(int, gpuCount, 0x37AF0, 0x3C7AC);
	T6_DX_FIELD(GfxResolutionCallback, resolutionCallback, 0x37AF4, 0x3C7B0);
	T6_DX_FIELD(unsigned int, multiSampleType, 0x37AF8, 0x3C7B8);
	T6_DX_FIELD(unsigned int, multiSampleQuality, 0x37AFC, 0x3C7BC);
	T6_DX_FIELD(unsigned short, sunShadowPartition, 0x37B00, 0x3C7C0);
	T6_DX_FIELD(unsigned short, spotShadowPartition, 0x37B02, 0x3C7C2);
	T6_DX_FIELD(int, targetWindowIndex, 0x37B08, 0x3C7D0);
	T6_DX_FIELD(int, windowCount, 0x37B0C, 0x3C7D4);
	T6_DX_FIELD(GfxWindowTargets, windows, 0x37B10, 0x3C7D8);
	T6_DX_FIELD(IDXGISwapChain *, swapChain, 0x37B24, 0x3C7F8);
	T6_DX_FIELD(ID3D11Texture2D *, backBuffer, 0x37B28, 0x3C800);
	T6_DX_FIELD(ID3D11Query *, flushGpuQuery, 0x37B2C, 0x3C808);
	};
};
#undef T6_DX_FIELD
static_assert(sizeof(void *) != 8 || sizeof(GfxWindowTarget) == 0x20, "GfxWindowTarget (x64)");
static_assert(sizeof(DXGI_MODE_DESC) == 0x1C, "DXGI_MODE_DESC");

extern DxGlobals dx;
#define DX(name) (dx.name.value)

#include "gfx_d3d/r_vidconfig.h"
extern vidConfig_t vidConfig;

// The renderer's thread state (0x28 bytes, the same on x64; the Store's r_glob is at 1427E7330)
struct GfxGlobals
{
	bool startedRenderThread;
	bool isMultiplayer;
	bool isZombie;
	volatile int endFrameFence;
	bool isRenderingRemoteUpdate;          // the render thread runs SCR_UpdateScreen itself
	volatile int screenUpdateNotify;
	volatile int remoteScreenUpdateNesting;  // another thread asks the render thread for screen updates
	volatile int remoteScreenUpdateInGame;
	volatile int remoteScreenUpdateLUI;
	unsigned char remoteScreenLastSceneResolveTarget;
	int backEndFrameCount;
	unsigned char frameBuffer;
};
static_assert(sizeof(GfxGlobals) == 0x28, "GfxGlobals");
extern GfxGlobals r_glob;
