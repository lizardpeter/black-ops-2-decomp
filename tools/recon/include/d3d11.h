// <d3d11.h> / <dxgi.h> COM interfaces: only the methods the reconstruction calls, at their vtable slots, called
// through C-style vtables (WINAPI: __stdcall on x86, the x64 convention on x64).
#pragma once

#include <dxgi.h>

#define T6_COM_CALL(obj, slot, type, ...) (((type)((*(void ***)(obj))[slot]))((obj), ##__VA_ARGS__))

typedef long HRESULT;

struct IUnknown;
struct ID3D11Resource;
struct ID3D11View;
struct ID3D11SamplerState;
struct ID3D11DeviceContext;
struct IDXGISwapChain;
struct IDXGIOutput;
struct IDXGIFactory1;
struct IDXGIAdapter1;
struct IDXGIDevice1;
struct ID3D11Device;
struct ID3D11Buffer;

#ifdef T6_D3D12  // the Direct3D 12 build has the SDK's own
#include <d3dcommon.h>
#else
typedef enum D3D_FEATURE_LEVEL
{
	D3D_FEATURE_LEVEL_10_0 = 0xA000,
	D3D_FEATURE_LEVEL_10_1 = 0xA100,
	D3D_FEATURE_LEVEL_11_0 = 0xB000,
} D3D_FEATURE_LEVEL;

typedef enum D3D_DRIVER_TYPE
{
	D3D_DRIVER_TYPE_UNKNOWN = 0,
	D3D_DRIVER_TYPE_HARDWARE = 1,
} D3D_DRIVER_TYPE;

#endif

#define D3D11_SDK_VERSION 7

typedef struct D3D11_BUFFER_DESC
{
	UINT ByteWidth;
	UINT Usage;           // D3D11_USAGE
	UINT BindFlags;
	UINT CPUAccessFlags;
	UINT MiscFlags;
	UINT StructureByteStride;
} D3D11_BUFFER_DESC;

typedef struct D3D11_TEXTURE3D_DESC
{
	UINT Width;
	UINT Height;
	UINT Depth;
	UINT MipLevels;
	UINT Format;          // DXGI_FORMAT
	UINT Usage;           // D3D11_USAGE
	UINT BindFlags;
	UINT CPUAccessFlags;
	UINT MiscFlags;
} D3D11_TEXTURE3D_DESC;

typedef struct D3D11_QUERY_DESC
{
	UINT Query;           // D3D11_QUERY: 0 event, 1 occlusion
	UINT MiscFlags;
} D3D11_QUERY_DESC;

#define D3D11_USAGE_DYNAMIC 2
#define D3D11_BIND_CONSTANT_BUFFER 4
#define D3D11_CPU_ACCESS_WRITE 0x10000

extern "C" __declspec(dllimport) HRESULT WINAPI CreateDXGIFactory1(const IID *riid, void **factory);
extern "C" __declspec(dllimport) HRESULT WINAPI D3D11CreateDevice(
	IDXGIAdapter1 *adapter, D3D_DRIVER_TYPE driverType, void *software, UINT flags,
	const D3D_FEATURE_LEVEL *featureLevels, UINT featureLevelCount, UINT sdkVersion,
	ID3D11Device **device, D3D_FEATURE_LEVEL *featureLevel, ID3D11DeviceContext **immediateContext);
extern "C" __declspec(dllimport) HRESULT WINAPI D3D11CreateDeviceAndSwapChain(
	IDXGIAdapter1 *adapter, D3D_DRIVER_TYPE driverType, void *software, UINT flags,
	const D3D_FEATURE_LEVEL *featureLevels, UINT featureLevelCount, UINT sdkVersion,
	const DXGI_SWAP_CHAIN_DESC *swapChainDesc, IDXGISwapChain **swapChain, ID3D11Device **device,
	D3D_FEATURE_LEVEL *featureLevel, ID3D11DeviceContext **immediateContext);

// IUnknown::Release (slot 2)
inline unsigned long IUnknown_Release(void *obj)
{
	return T6_COM_CALL(obj, 2, unsigned long(WINAPI *)(void *));
}

// IUnknown::QueryInterface (slot 0)
inline HRESULT IUnknown_QueryInterface(void *obj, const IID *riid, void **out)
{
	return T6_COM_CALL(obj, 0, HRESULT(WINAPI *)(void *, const IID *, void **), riid, out);
}

// IDXGIObject::GetParent (slot 6)
inline HRESULT IDXGIObject_GetParent(void *obj, const IID *riid, void **parent)
{
	return T6_COM_CALL(obj, 6, HRESULT(WINAPI *)(void *, const IID *, void **), riid, parent);
}

// IDXGIFactory1: MakeWindowAssociation (slot 8), EnumAdapters1 (slot 12)
inline HRESULT IDXGIFactory1_MakeWindowAssociation(IDXGIFactory1 *factory, HWND window, UINT flags)
{
	return T6_COM_CALL(factory, 8, HRESULT(WINAPI *)(IDXGIFactory1 *, HWND, UINT), window, flags);
}
inline HRESULT IDXGIFactory1_EnumAdapters1(IDXGIFactory1 *factory, UINT index, IDXGIAdapter1 **adapter)
{
	return T6_COM_CALL(factory, 12, HRESULT(WINAPI *)(IDXGIFactory1 *, UINT, IDXGIAdapter1 **), index, adapter);
}
// IDXGIFactory::CreateSwapChain (slot 10)
inline HRESULT IDXGIFactory1_CreateSwapChain(IDXGIFactory1 *factory, void *device, DXGI_SWAP_CHAIN_DESC *desc,
                                             IDXGISwapChain **swapChain)
{
	return T6_COM_CALL(factory, 10, HRESULT(WINAPI *)(IDXGIFactory1 *, void *, DXGI_SWAP_CHAIN_DESC *, IDXGISwapChain **),
	                   device, desc, swapChain);
}

// IDXGIAdapter: EnumOutputs (slot 7), GetDesc (slot 8)
inline HRESULT IDXGIAdapter_EnumOutputs(void *adapter, UINT index, IDXGIOutput **output)
{
	return T6_COM_CALL(adapter, 7, HRESULT(WINAPI *)(void *, UINT, IDXGIOutput **), index, output);
}
inline HRESULT IDXGIAdapter_GetDesc(void *adapter, DXGI_ADAPTER_DESC *desc)
{
	return T6_COM_CALL(adapter, 8, HRESULT(WINAPI *)(void *, DXGI_ADAPTER_DESC *), desc);
}

// IDXGIOutput::GetDisplayModeList (slot 8)
inline HRESULT IDXGIOutput_GetDisplayModeList(IDXGIOutput *output, DXGI_FORMAT format, UINT flags, UINT *count,
                                              DXGI_MODE_DESC *modes)
{
	return T6_COM_CALL(output, 8, HRESULT(WINAPI *)(IDXGIOutput *, DXGI_FORMAT, UINT, UINT *, DXGI_MODE_DESC *), format,
	                   flags, count, modes);
}

// IDXGIOutput::GetDesc (slot 7)
inline HRESULT IDXGIOutput_GetDesc(IDXGIOutput *output, DXGI_OUTPUT_DESC *desc)
{
	return T6_COM_CALL(output, 7, HRESULT(WINAPI *)(IDXGIOutput *, DXGI_OUTPUT_DESC *), desc);
}

// ID3D11Device: CreateBuffer (slot 3), CheckMultisampleQualityLevels (slot 30)
inline HRESULT ID3D11Device_CreateBuffer(ID3D11Device *device, const D3D11_BUFFER_DESC *desc, const void *initialData,
                                         ID3D11Buffer **buffer)
{
	return T6_COM_CALL(device, 3, HRESULT(WINAPI *)(ID3D11Device *, const D3D11_BUFFER_DESC *, const void *,
	                                                ID3D11Buffer **), desc, initialData, buffer);
}
inline HRESULT ID3D11Device_CheckMultisampleQualityLevels(ID3D11Device *device, DXGI_FORMAT format, UINT sampleCount,
                                                          UINT *numQualityLevels)
{
	return T6_COM_CALL(device, 30, HRESULT(WINAPI *)(ID3D11Device *, DXGI_FORMAT, UINT, UINT *), format, sampleCount,
	                   numQualityLevels);
}

// ID3D11DeviceContext: VSSetConstantBuffers (slot 7), PSSetConstantBuffers (slot 16)
inline void ID3D11DeviceContext_VSSetConstantBuffers(ID3D11DeviceContext *context, UINT startSlot, UINT numBuffers,
                                                     ID3D11Buffer *const *buffers)
{
	T6_COM_CALL(context, 7, void(WINAPI *)(ID3D11DeviceContext *, UINT, UINT, ID3D11Buffer *const *), startSlot,
	            numBuffers, buffers);
}
inline void ID3D11DeviceContext_PSSetConstantBuffers(ID3D11DeviceContext *context, UINT startSlot, UINT numBuffers,
                                                     ID3D11Buffer *const *buffers)
{
	T6_COM_CALL(context, 16, void(WINAPI *)(ID3D11DeviceContext *, UINT, UINT, ID3D11Buffer *const *), startSlot,
	            numBuffers, buffers);
}

// ID3D11DeviceContext: Map (slot 14), Unmap (slot 15)
typedef struct D3D11_MAPPED_SUBRESOURCE
{
	void *pData;
	UINT RowPitch;
	UINT DepthPitch;
} D3D11_MAPPED_SUBRESOURCE;
#define D3D11_MAP_WRITE_DISCARD 4
inline HRESULT ID3D11DeviceContext_Map(ID3D11DeviceContext *context, void *resource, UINT subresource, UINT mapType,
                                       UINT mapFlags, D3D11_MAPPED_SUBRESOURCE *mapped)
{
	return T6_COM_CALL(context, 14, HRESULT(WINAPI *)(ID3D11DeviceContext *, void *, UINT, UINT, UINT,
	                                                  D3D11_MAPPED_SUBRESOURCE *), resource, subresource, mapType,
	                   mapFlags, mapped);
}
inline void ID3D11DeviceContext_Unmap(ID3D11DeviceContext *context, void *resource, UINT subresource)
{
	T6_COM_CALL(context, 15, void(WINAPI *)(ID3D11DeviceContext *, void *, UINT), resource, subresource);
}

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

// ID3D11DeviceContext: OMSetRenderTargets (slot 33), OMGetRenderTargets (slot 89)
struct ID3D11RenderTargetView;
struct ID3D11DepthStencilView;
inline void ID3D11DeviceContext_OMSetRenderTargets(ID3D11DeviceContext *context, UINT numViews,
                                                   ID3D11RenderTargetView *const *renderTargets,
                                                   ID3D11DepthStencilView *depthStencil)
{
	T6_COM_CALL(context, 33, void(WINAPI *)(ID3D11DeviceContext *, UINT, ID3D11RenderTargetView *const *,
	                                        ID3D11DepthStencilView *), numViews, renderTargets, depthStencil);
}
inline void ID3D11DeviceContext_OMGetRenderTargets(ID3D11DeviceContext *context, UINT numViews,
                                                   ID3D11RenderTargetView **renderTargets,
                                                   ID3D11DepthStencilView **depthStencil)
{
	T6_COM_CALL(context, 89, void(WINAPI *)(ID3D11DeviceContext *, UINT, ID3D11RenderTargetView **,
	                                        ID3D11DepthStencilView **), numViews, renderTargets, depthStencil);
}

// IDXGIDevice1::SetMaximumFrameLatency (slot 12)
inline HRESULT IDXGIDevice1_SetMaximumFrameLatency(IDXGIDevice1 *device, UINT maxLatency)
{
	return T6_COM_CALL(device, 12, HRESULT(WINAPI *)(IDXGIDevice1 *, UINT), maxLatency);
}

// IDXGIFactory5::CheckFeatureSupport (slot 28: IDXGIFactory1 ends at 13, IDXGIFactory2 adds 14-24, 3 25, 4 26-27)
#define DXGI_FEATURE_PRESENT_ALLOW_TEARING 0
inline HRESULT IDXGIFactory5_CheckFeatureSupport(void *factory5, UINT feature, void *data, UINT size)
{
	return T6_COM_CALL(factory5, 28, HRESULT(WINAPI *)(void *, UINT, void *, UINT), feature, data, size);
}
#define DXGI_PRESENT_ALLOW_TEARING 0x200

// IDXGISwapChain2 (IDXGISwapChain 0-17, IDXGISwapChain1 18-28): SetMaximumFrameLatency (31),
// GetFrameLatencyWaitableObject (33)
inline HRESULT IDXGISwapChain2_SetMaximumFrameLatency(void *swapChain2, UINT maxLatency)
{
	return T6_COM_CALL(swapChain2, 31, HRESULT(WINAPI *)(void *, UINT), maxLatency);
}
inline HANDLE IDXGISwapChain2_GetFrameLatencyWaitableObject(void *swapChain2)
{
	return T6_COM_CALL(swapChain2, 33, HANDLE(WINAPI *)(void *));
}

// IDXGISwapChain::GetDesc (slot 12)
inline HRESULT IDXGISwapChain_GetDesc(IDXGISwapChain *swapChain, DXGI_SWAP_CHAIN_DESC *desc)
{
	return T6_COM_CALL(swapChain, 12, HRESULT(WINAPI *)(IDXGISwapChain *, DXGI_SWAP_CHAIN_DESC *), desc);
}

// IDXGISwapChain::ResizeBuffers (slot 13)
inline HRESULT IDXGISwapChain_ResizeBuffers(IDXGISwapChain *swapChain, UINT bufferCount, UINT width, UINT height,
                                            DXGI_FORMAT format, UINT flags)
{
	return T6_COM_CALL(swapChain, 13, HRESULT(WINAPI *)(IDXGISwapChain *, UINT, UINT, UINT, DXGI_FORMAT, UINT),
	                   bufferCount, width, height, format, flags);
}

// IDXGISwapChain: Present (slot 8), GetFullscreenState (slot 11), GetContainingOutput (slot 15)
inline HRESULT IDXGISwapChain_GetContainingOutput(IDXGISwapChain *swapChain, IDXGIOutput **output)
{
	return T6_COM_CALL(swapChain, 15, HRESULT(WINAPI *)(IDXGISwapChain *, IDXGIOutput **), output);
}
inline HRESULT IDXGISwapChain_Present(IDXGISwapChain *swapChain, UINT syncInterval, UINT flags)
{
	return T6_COM_CALL(swapChain, 8, HRESULT(WINAPI *)(IDXGISwapChain *, UINT, UINT), syncInterval, flags);
}
// IDXGISwapChain::SetFullscreenState (slot 10), ResizeTarget (slot 14)
inline HRESULT IDXGISwapChain_SetFullscreenState(IDXGISwapChain *swapChain, BOOL fullscreen, IDXGIOutput *target)
{
	return T6_COM_CALL(swapChain, 10, HRESULT(WINAPI *)(IDXGISwapChain *, BOOL, IDXGIOutput *), fullscreen, target);
}
inline HRESULT IDXGISwapChain_ResizeTarget(IDXGISwapChain *swapChain, const DXGI_MODE_DESC *mode)
{
	return T6_COM_CALL(swapChain, 14, HRESULT(WINAPI *)(IDXGISwapChain *, const DXGI_MODE_DESC *), mode);
}
inline HRESULT IDXGISwapChain_GetFullscreenState(IDXGISwapChain *swapChain, BOOL *fullscreen, IDXGIOutput **target)
{
	return T6_COM_CALL(swapChain, 11, HRESULT(WINAPI *)(IDXGISwapChain *, BOOL *, IDXGIOutput **), fullscreen,
	                   target);
}

// ID3D11View::GetResource (slot 7)
inline void ID3D11View_GetResource(ID3D11View *view, ID3D11Resource **resource)
{
	T6_COM_CALL(view, 7, void(WINAPI *)(ID3D11View *, ID3D11Resource **), resource);
}

// ID3D11DeviceContext: CopyResource (slot 47), ResolveSubresource (slot 57)
inline void ID3D11DeviceContext_CopyResource(ID3D11DeviceContext *context, ID3D11Resource *dst, ID3D11Resource *src)
{
	T6_COM_CALL(context, 47, void(WINAPI *)(ID3D11DeviceContext *, ID3D11Resource *, ID3D11Resource *), dst, src);
}
inline void ID3D11DeviceContext_ResolveSubresource(ID3D11DeviceContext *context, ID3D11Resource *dst, UINT dstSub,
                                                   ID3D11Resource *src, UINT srcSub, DXGI_FORMAT format)
{
	T6_COM_CALL(context, 57,
	            void(WINAPI *)(ID3D11DeviceContext *, ID3D11Resource *, UINT, ID3D11Resource *, UINT, DXGI_FORMAT),
	            dst, dstSub, src, srcSub, format);
}

// D3D11_INPUT_ELEMENT_DESC (size 0x1C on x86, 0x20 on x64) and D3D11_RECT (size 0x10).
typedef struct D3D11_INPUT_ELEMENT_DESC
{
	const char *SemanticName;
	UINT SemanticIndex;
	UINT Format;
	UINT InputSlot;
	UINT AlignedByteOffset;
	UINT InputSlotClass;
	UINT InstanceDataStepRate;
} D3D11_INPUT_ELEMENT_DESC;

typedef struct D3D11_RECT
{
	int left, top, right, bottom;
} D3D11_RECT;

// ID3D11Device::CreateTexture2D's description (gfx_d3d/jpeg_screenshot_store.cpp)
typedef struct D3D11_TEXTURE2D_DESC
{
	UINT Width;
	UINT Height;
	UINT MipLevels;
	UINT ArraySize;
	UINT Format;
	DXGI_SAMPLE_DESC SampleDesc;
	UINT Usage;
	UINT BindFlags;
	UINT CPUAccessFlags;
	UINT MiscFlags;
} D3D11_TEXTURE2D_DESC;
#define D3D11_USAGE_STAGING 3
#define D3D11_CPU_ACCESS_READ 0x20000
#define D3D11_MAP_READ 1
