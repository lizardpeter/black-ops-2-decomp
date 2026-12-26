// enhanced/include/enhanced/gfx_dx12/dx_dxgi.h: the DXGI interfaces the Direct3D 12 renderer calls (dxgi1_6.h), which
// the open Direct3D headers leave out. A method it doesn't call is `_` with its place in the table.
#pragma once
#ifdef T6_D3D12
#include <d3d12.h>
#include <dxgi.h>

#define DX_UNUSED(place) virtual HRESULT STDMETHODCALLTYPE _##place() = 0;

struct DXGI_ADAPTER_DESC1
{
	WCHAR Description[128];
	UINT VendorId, DeviceId, SubSysId, Revision;
	SIZE_T DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory;
	LUID AdapterLuid;
	UINT Flags;
};
enum : UINT { DXGI_ADAPTER_FLAG_SOFTWARE = 2 };

struct DXGI_SWAP_CHAIN_DESC1
{
	UINT Width, Height;
	DXGI_FORMAT Format;
	BOOL Stereo;
	DXGI_SAMPLE_DESC SampleDesc;
	UINT BufferUsage;
	UINT BufferCount;
	UINT Scaling;  // 0 stretch, 1 none
	DXGI_SWAP_EFFECT SwapEffect;
	UINT AlphaMode;
	UINT Flags;
};

struct __declspec(uuid("aec22fb8-76f3-4639-9be0-28eb43a67a2e")) __declspec(novtable) IDXGIObject : public IUnknown
{
	DX_UNUSED(3) DX_UNUSED(4) DX_UNUSED(5)
	virtual HRESULT STDMETHODCALLTYPE GetParent(REFIID riid, void **parent) = 0;
};

struct IDXGIOutput;

struct __declspec(uuid("29038f61-3839-4626-91fd-086879011a05")) __declspec(novtable) IDXGIAdapter1 : public IDXGIObject
{
	virtual HRESULT STDMETHODCALLTYPE EnumOutputs(UINT output, IDXGIOutput **out) = 0;
	DX_UNUSED(8) DX_UNUSED(9)
	virtual HRESULT STDMETHODCALLTYPE GetDesc1(DXGI_ADAPTER_DESC1 *desc) = 0;
};

struct __declspec(uuid("3d585d5a-bd4a-489e-b1f4-3dbcb6452ffb")) __declspec(novtable) IDXGISwapChain4 : public IDXGIObject
{
	DX_UNUSED(7)
	virtual HRESULT STDMETHODCALLTYPE Present(UINT syncInterval, UINT flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetBuffer(UINT buffer, REFIID riid, void **surface) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetFullscreenState(BOOL fullscreen, IDXGIOutput *target) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetFullscreenState(BOOL *fullscreen, IDXGIOutput **target) = 0;
	DX_UNUSED(12)
	virtual HRESULT STDMETHODCALLTYPE ResizeBuffers(UINT count, UINT width, UINT height, DXGI_FORMAT format, UINT flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE ResizeTarget(const DXGI_MODE_DESC *mode) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetContainingOutput(IDXGIOutput **output) = 0;
	DX_UNUSED(16) DX_UNUSED(17)
	virtual HRESULT STDMETHODCALLTYPE GetDesc1(DXGI_SWAP_CHAIN_DESC1 *desc) = 0;
	DX_UNUSED(19) DX_UNUSED(20) DX_UNUSED(21) DX_UNUSED(22) DX_UNUSED(23) DX_UNUSED(24) DX_UNUSED(25) DX_UNUSED(26)
	DX_UNUSED(27) DX_UNUSED(28) DX_UNUSED(29) DX_UNUSED(30)
	virtual HRESULT STDMETHODCALLTYPE SetMaximumFrameLatency(UINT frames) = 0;
	DX_UNUSED(32)
	virtual HANDLE STDMETHODCALLTYPE GetFrameLatencyWaitableObject() = 0;
	DX_UNUSED(34) DX_UNUSED(35)
	virtual UINT STDMETHODCALLTYPE GetCurrentBackBufferIndex() = 0;
	virtual HRESULT STDMETHODCALLTYPE CheckColorSpaceSupport(DXGI_COLOR_SPACE_TYPE space, UINT *support) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetColorSpace1(DXGI_COLOR_SPACE_TYPE space) = 0;
	DX_UNUSED(39)
	virtual HRESULT STDMETHODCALLTYPE SetHDRMetaData(UINT type, UINT size, void *data) = 0;
};

struct __declspec(uuid("c1b6694f-ff09-44a9-b03c-77900a0a1d17")) __declspec(novtable) IDXGIFactory6 : public IDXGIObject
{
	DX_UNUSED(7)
	virtual HRESULT STDMETHODCALLTYPE MakeWindowAssociation(HWND window, UINT flags) = 0;
	DX_UNUSED(9) DX_UNUSED(10) DX_UNUSED(11)
	virtual HRESULT STDMETHODCALLTYPE EnumAdapters1(UINT adapter, IDXGIAdapter1 **out) = 0;
	DX_UNUSED(13) DX_UNUSED(14)
	virtual HRESULT STDMETHODCALLTYPE CreateSwapChainForHwnd(IUnknown *queue, HWND window, const DXGI_SWAP_CHAIN_DESC1 *desc,
	                                                         const void *fullscreenDesc, IDXGIOutput *restrictTo, IUnknown **swapChain) = 0;
	DX_UNUSED(16) DX_UNUSED(17) DX_UNUSED(18) DX_UNUSED(19) DX_UNUSED(20) DX_UNUSED(21) DX_UNUSED(22) DX_UNUSED(23) DX_UNUSED(24)
	DX_UNUSED(25) DX_UNUSED(26)
	virtual HRESULT STDMETHODCALLTYPE EnumWarpAdapter(REFIID riid, void **adapter) = 0;
	virtual HRESULT STDMETHODCALLTYPE CheckFeatureSupport(UINT feature, void *data, UINT size) = 0;
	virtual HRESULT STDMETHODCALLTYPE EnumAdapterByGpuPreference(UINT adapter, UINT preference, REFIID riid, void **out) = 0;
};
#undef DX_UNUSED

typedef HRESULT (STDMETHODCALLTYPE *CreateDXGIFactory2Function)(UINT flags, REFIID riid, void **factory);
#endif  // T6_D3D12
