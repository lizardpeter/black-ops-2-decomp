// enhanced/include/enhanced/gfx_dx12/dx_device.h: the Direct3D 12 renderer's device layer (docs/d3d12-renderer.md): the
// device, its queue, the descriptor heaps, the swap chain on the game's window and the frame loop around it. The files
// shared with the Vulkan renderer (enhanced/gfx_vk/, under T6_EXPLICIT) and the engine's functions are built on this and
// the other dx_ headers, which give the same names as the vk_ ones.
//
// d3d12.dll and dxgi.dll are loaded when the renderer is made, not imported: the DLL holds the other renderers too, and
// a game running one of those never touches them. Freestanding: no C++ library.
#pragma once
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_dxgi.h"
#include <stdint.h>

namespace gfx {

#define API_NAME "Direct3D 12"

struct OcclusionPool;

using DeviceSize = uint64_t;
using PixelFormat = DXGI_FORMAT;
using ViewHandle = uint32_t;  // a descriptor: its heap in the top bits, its place in the rest; 0 is none
using AspectFlags = uint32_t;
using Commands = ID3D12GraphicsCommandList *;
using QueryPoolHandle = OcclusionPool *;
using MemoryHandle = ID3D12Heap *;
using DrawTopology = D3D12_PRIMITIVE_TOPOLOGY;
constexpr DrawTopology TOPOLOGY_TRIANGLE_LIST = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST, TOPOLOGY_TRIANGLE_STRIP = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
constexpr AspectFlags ASPECT_COLOR = 1, ASPECT_DEPTH = 2, ASPECT_STENCIL = 4;

struct Device;

struct Extent
{
	uint32_t width, height;
};

// -- the low latency modes (docs/low-latency.md; vk_latency.h says what each does). Here (dx_latency.cpp):
// - Reflex: NVAPI's NvAPI_D3D_SetSleepMode, Sleep and SetLatencyMarker, from the driver's nvapi64.dll.
// - Anti-Lag 2: the interface AMD's driver gives to its Anti-Lag 2 SDK.
// - Intel Xe Low Latency: Intel's libxell.dll, next to the game.
// - the built-in one works from the count of frames the GPU has finished, which is the frames' fence.
enum LatencyMode : uint32_t
{
	LATENCY_OFF,
	LATENCY_BUILT_IN,
	LATENCY_REFLEX,
	LATENCY_REFLEX_BOOST,
	LATENCY_ANTI_LAG,
	LATENCY_XELL,
	LATENCY_MODES,
};

enum LatencyMarker : uint32_t  // NVAPI's numbers, and XeLL's
{
	LATENCY_SIMULATION_START = 0,
	LATENCY_SIMULATION_END = 1,
	LATENCY_SUBMIT_START = 2,
	LATENCY_SUBMIT_END = 3,
	LATENCY_PRESENT_START = 4,
	LATENCY_PRESENT_END = 5,
	LATENCY_INPUT_SAMPLE = 6,
};

struct NvSleepMode;
struct NvLatencyMarker;
struct XellSleepMode;
struct XellContext;
struct AntiLagApi;

struct Latency
{
	volatile uint64_t submitted;     // frames submitted: the value the last one signals on the frames' fence
	volatile uint32_t mode;
	uint64_t drawn;                  // the render thread's frame, 0 when what it presents isn't one of the game's frames
	uint64_t presented;              // the last number given to a present (they must go up)
	void (*onSubmit)(void);
	void (*onPresent)(bool returned);
	double (*now)(void);
	double waited;                   // how long the render thread waited since the last submission for a free frame slot
	                                 // and for the swap chain to take another frame
	// what this GPU's driver has; null without it
	struct
	{
		int32_t (__cdecl *SetSleepMode)(IUnknown *device, NvSleepMode *mode);
		int32_t (__cdecl *Sleep)(IUnknown *device);
		int32_t (__cdecl *SetLatencyMarker)(IUnknown *device, NvLatencyMarker *marker);
	} reflex;
	AntiLagApi *antiLag;
	struct
	{
		XellContext *context;
		int32_t (__cdecl *DestroyContext)(XellContext *context);
		int32_t (__cdecl *SetSleepMode)(XellContext *context, const XellSleepMode *mode);
		int32_t (__cdecl *Sleep)(XellContext *context, uint32_t frame);
		int32_t (__cdecl *AddMarkerData)(XellContext *context, uint32_t frame, int32_t marker);
	} xell;
};

// Finds the modes, once the device exists; and their end, the GPU done.
void CreateLatency(Device *device);
void DestroyLatency(Device *device);
bool LatencyHas(const Device *device, uint32_t mode);
// The mode from the next LatencySleep on. The thread that calls LatencySleep.
void LatencySetMode(Device *device, uint32_t mode);
// The start of frame `frame`, before it reads its input: returns when the driver thinks it should.
void LatencySleep(Device *device, uint64_t frame);
void LatencyMark(Device *device, uint64_t frame, LatencyMarker marker);
bool LatencyWaitFinished(const Device *device, uint64_t count, uint64_t timeout);

// -- what the game supplies
struct Host
{
	PFN_D3D12_CREATE_DEVICE createDevice;
	PFN_D3D12_SERIALIZE_ROOT_SIGNATURE serializeRootSignature;
	PFN_D3D12_GET_DEBUG_INTERFACE getDebugInterface;
	CreateDXGIFactory2Function createFactory;
	bool debug;     // the debug layer, where it is installed
	bool software;  // WARP, for tests
	void *window;
	void (*message)(const char *text);
	bool (*windowSize)(const Host *host, uint32_t *width, uint32_t *height);
};

// -- descriptors: one heap of each kind for the renderer's life. A texture's or sampler's descriptor stays where it was
// made, and a draw points its root tables straight at it, so nothing is copied to draw.
enum DescriptorKind : uint32_t
{
	DESCRIPTOR_TEXTURE = 1,
	DESCRIPTOR_SAMPLER,
	DESCRIPTOR_COLOR,
	DESCRIPTOR_DEPTH,
	DESCRIPTOR_KINDS,
};
enum : uint32_t { DESCRIPTOR_KIND_SHIFT = 28, DESCRIPTOR_INDEX = (1u << DESCRIPTOR_KIND_SHIFT) - 1, TEXTURE_DESCRIPTORS = 65536 };

struct DescriptorHeap
{
	ID3D12DescriptorHeap *heap;
	D3D12_CPU_DESCRIPTOR_HANDLE cpu;
	D3D12_GPU_DESCRIPTOR_HANDLE gpu;
	uint32_t step, size;
	uint32_t used;                      // taken from the end so far
	uint32_t freeCount;
	uint32_t free[TEXTURE_DESCRIPTORS];  // given back
	volatile int lock;
};

enum : uint32_t { MAX_SWAPCHAIN_IMAGES = 3, FRAME_SLOTS = 2, FRAME_MAX_COMMAND_LISTS = 1024 };

struct Swapchain
{
	IDXGISwapChain4 *handle;
	DXGI_FORMAT format;
	Extent extent;
	uint32_t imageCount;
	ID3D12Resource *images[MAX_SWAPCHAIN_IMAGES];
	ViewHandle views[MAX_SWAPCHAIN_IMAGES];
	HANDLE ready;   // signalled when it can take another frame
	UINT flags;
	bool vsync;
	bool hdr;       // the HDR10 signal (P0194): the back buffer takes hdr.hlsl's present_ps and nothing else
	bool resize;    // its buffers no longer go with its state: made again before the next frame
};

struct FrameSlot
{
	ID3D12CommandAllocator *allocator;
	uint64_t finished;  // the frames' fence once the slot's last submission has run
};

struct Device
{
	Host host;
	IDXGIFactory6 *factory;
	IDXGIAdapter1 *adapter;
	DXGI_ADAPTER_DESC1 adapterDesc;
	ID3D12Device *handle;
	ID3D12CommandQueue *queue;
	ID3D12Fence *fence;                       // counts the frames' submissions
	ID3D12GraphicsCommandList *begin, *end;   // the back buffer's change into a target and back
	D3D12_FEATURE_DATA_D3D12_OPTIONS options;
	bool tearing;                             // presents without v-sync may tear (and so go at any rate)
	bool fullScreenExclusive;
	Latency latency;
	Swapchain swapchain;
	DescriptorHeap descriptors[DESCRIPTOR_KINDS];
	FrameSlot frames[FRAME_SLOTS];
	uint32_t frameNumber;
	uint32_t imageIndex;
	bool recording;
	bool imageHeld;            // the last frame ended without presenting: the next draws on into the same image
	bool exclusiveRequested, exclusiveHeld, exclusiveRefused;
	bool lost;
	mutable volatile int queueLock;
};

struct FullScreenRequest
{
	bool exclusive;
	HMONITOR monitor;
};

struct SwapchainDesc
{
	uint32_t width, height;
	bool vsync;
	const void *next;         // a FullScreenRequest
	const void *refusedNext;  // what to ask for instead if the first is refused
	float hdrPeak;            // above 0: HDR10 if it can be had, for a display with this peak in nits
};

enum FrameStatus : uint32_t
{
	FRAME_OK,
	FRAME_OUT_OF_DATE,
	FRAME_FULLSCREEN_LOST,
	FRAME_FAILED,
};

bool CreateDevice(Device *device, const Host *host);
void DestroyDevice(Device *device);
bool CreateSwapchain(Device *device, const SwapchainDesc *desc);
void DestroySwapchain(Device *device);
FrameStatus BeginFrame(Device *device, Commands *commands);
FrameStatus EndFrame(Device *device, const Commands *commands, uint32_t commandCount, bool present);
bool WaitFrame(Device *device, uint32_t frame);
bool AcquireFullScreenExclusive(Device *device);
void ReleaseFullScreenExclusive(Device *device);
bool FrameFinished(const Device *device, uint32_t frame);
// The queue, from any thread: lists run in order; then `fence` gets `value`.
void SubmitToQueue(const Device *device, uint32_t count, const Commands *commands, ID3D12Fence *fence, uint64_t value);
void WaitDeviceIdle(const Device *device);
// Waits (at most `milliseconds`) for the fence to reach the value.
bool WaitForFence(ID3D12Fence *fence, uint64_t value, uint32_t milliseconds = 0xFFFFFFFFu);

// A place in a heap, 0 when it is full; and the place's two addresses.
ViewHandle TakeDescriptor(Device *device, DescriptorKind kind);
void ReturnDescriptor(const Device *device, ViewHandle view);
inline D3D12_CPU_DESCRIPTOR_HANDLE CpuDescriptor(const Device *device, ViewHandle view)
{
	const DescriptorHeap &heap = device->descriptors[view >> DESCRIPTOR_KIND_SHIFT];
	return {heap.cpu.ptr + static_cast<SIZE_T>(view & DESCRIPTOR_INDEX) * heap.step};
}
inline D3D12_GPU_DESCRIPTOR_HANDLE GpuDescriptor(const Device *device, ViewHandle view)
{
	const DescriptorHeap &heap = device->descriptors[view >> DESCRIPTOR_KIND_SHIFT];
	return {heap.gpu.ptr + static_cast<uint64_t>(view & DESCRIPTOR_INDEX) * heap.step};
}

// Occlusion counters (vk_query.h).
bool CreateOcclusionPool(Device *device, uint32_t count, QueryPoolHandle *pool);
void DestroyOcclusionPool(Device *device, QueryPoolHandle pool);
void BeginOcclusion(Device *device, Commands commands, QueryPoolHandle pool, uint32_t slot);
void EndOcclusion(Device *device, Commands commands, QueryPoolHandle pool, uint32_t slot);
bool ReadOcclusion(const Device *device, QueryPoolHandle pool, uint32_t slot, uint64_t *samples);

inline bool SwapchainReady(const Device *device) { return device->swapchain.handle != nullptr; }

template <class T>
inline void Release(T *&object)
{
	if (object != nullptr)
		object->Release();
	object = nullptr;
}

}  // namespace gfx
#endif  // T6_D3D12
