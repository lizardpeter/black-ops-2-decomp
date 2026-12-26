// enhanced/gfx_dx12/dx_device.cpp: the Direct3D 12 device, its swap chain and the frame loop (dx_device.h).
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_device.h"
#include "enhanced/gfx_vk/vk_lock.h"

#include <string.h>

namespace gfx {
namespace {

enum : uint32_t { DXGI_SWAP_CHAIN_TEARING = 2048, DXGI_SWAP_CHAIN_WAITABLE = 64, DXGI_SWAP_CHAIN_MODE_SWITCH = 2, DXGI_PRESENT_TEARING = 0x200 };

void Message(const Device *device, const char *text)
{
	if (device->host.message != nullptr)
		device->host.message(text);
}

bool Fail(Device *device, const char *text)
{
	Message(device, text);
	DestroyDevice(device);
	return false;
}

bool CreateDescriptors(Device *device, DescriptorKind kind, D3D12_DESCRIPTOR_HEAP_TYPE type, uint32_t size, bool shaders)
{
	DescriptorHeap &heap = device->descriptors[kind];
	D3D12_DESCRIPTOR_HEAP_DESC desc = {};
	desc.Type = type;
	desc.NumDescriptors = size;
	desc.Flags = shaders ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
	if (FAILED(device->handle->CreateDescriptorHeap(&desc, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void **>(&heap.heap))))
		return false;
	heap.cpu = heap.heap->GetCPUDescriptorHandleForHeapStart();
	if (shaders)
		heap.gpu = heap.heap->GetGPUDescriptorHandleForHeapStart();
	heap.step = device->handle->GetDescriptorHandleIncrementSize(type);
	heap.size = size;
	return true;
}

// The adapter the game draws with: the fastest that runs Direct3D 12 (a laptop's own chip after its graphics card).
bool ChooseAdapter(Device *device)
{
	if (device->host.software)
		return SUCCEEDED(device->factory->EnumWarpAdapter(__uuidof(IDXGIAdapter1), reinterpret_cast<void **>(&device->adapter)));
	const UINT HIGH_PERFORMANCE = 2;
	for (UINT i = 0;; ++i)
	{
		IDXGIAdapter1 *adapter = nullptr;
		if (FAILED(device->factory->EnumAdapterByGpuPreference(i, HIGH_PERFORMANCE, __uuidof(IDXGIAdapter1), reinterpret_cast<void **>(&adapter))))
			return false;
		DXGI_ADAPTER_DESC1 desc = {};
		adapter->GetDesc1(&desc);
		if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) &&
		    SUCCEEDED(device->host.createDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), nullptr)))
		{
			device->adapter = adapter;
			return true;
		}
		adapter->Release();
	}
}

bool CreateList(Device *device, ID3D12CommandAllocator *allocator, ID3D12GraphicsCommandList **list)
{
	if (FAILED(device->handle->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator, nullptr,
	        __uuidof(ID3D12GraphicsCommandList), reinterpret_cast<void **>(list))))
		return false;
	(*list)->Close();
	return true;
}

// A list that only moves the back buffer between presenting and drawing.
bool RecordBackBuffer(Device *device, ID3D12GraphicsCommandList *list, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
{
	if (FAILED(list->Reset(device->frames[device->frameNumber % FRAME_SLOTS].allocator, nullptr)))
		return false;
	D3D12_RESOURCE_BARRIER barrier = {};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Transition.pResource = device->swapchain.images[device->imageIndex];
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	barrier.Transition.StateBefore = from;
	barrier.Transition.StateAfter = to;
	list->ResourceBarrier(1, &barrier);
	return SUCCEEDED(list->Close());
}

void ReleaseBackBuffers(Device *device)
{
	Swapchain &swapchain = device->swapchain;
	for (uint32_t i = 0; i < MAX_SWAPCHAIN_IMAGES; ++i)
	{
		ReturnDescriptor(device, swapchain.views[i]);
		swapchain.views[i] = 0;
		Release(swapchain.images[i]);
	}
	device->imageHeld = false;
}

bool TakeBackBuffers(Device *device)
{
	Swapchain &swapchain = device->swapchain;
	for (uint32_t i = 0; i < swapchain.imageCount; ++i)
	{
		if (FAILED(swapchain.handle->GetBuffer(i, __uuidof(ID3D12Resource), reinterpret_cast<void **>(&swapchain.images[i]))))
			return false;
		swapchain.views[i] = TakeDescriptor(device, DESCRIPTOR_COLOR);
		if (swapchain.views[i] == 0)
			return false;
		device->handle->CreateRenderTargetView(swapchain.images[i], nullptr, CpuDescriptor(device, swapchain.views[i]));
	}
	DXGI_SWAP_CHAIN_DESC1 desc = {};
	swapchain.handle->GetDesc1(&desc);
	swapchain.extent = {desc.Width, desc.Height};
	return true;
}

// The swap chain's buffers are the HDR10 signal (SMPTE ST 2084, Rec. 2020) from now on, made for a display with this peak.
// False when the output can't take it.
bool SetHdr10(IDXGISwapChain4 *swapchain, float peak)
{
	const DXGI_COLOR_SPACE_TYPE HDR10 = DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
	UINT support = 0;
	if (FAILED(swapchain->CheckColorSpaceSupport(HDR10, &support)) || !(support & 1) || FAILED(swapchain->SetColorSpace1(HDR10)))
		return false;
	// DXGI_HDR_METADATA_HDR10: Rec. 2020's primaries and D65 in 50000ths, brightness in nits (the darkest in 10000ths). The
	// picture is rolled off for this display already, so a television has nothing left to map.
	struct
	{
		UINT16 red[2], green[2], blue[2], white[2];
		UINT brightest, darkest;
		UINT16 brightestContent, brightestAverage;
	} metadata = {{35400, 14600}, {8500, 39850}, {6550, 2300}, {15635, 16450}, static_cast<UINT>(peak), 1, static_cast<UINT16>(peak), static_cast<UINT16>(peak * 0.5f)};
	swapchain->SetHDRMetaData(1, sizeof(metadata), &metadata);
	return true;
}

// The buffers made again at `width` x `height` (0: the window's). The GPU must be done with them.
bool ResizeBackBuffers(Device *device, uint32_t width, uint32_t height)
{
	Swapchain &swapchain = device->swapchain;
	ReleaseBackBuffers(device);
	swapchain.resize = false;
	return SUCCEEDED(swapchain.handle->ResizeBuffers(swapchain.imageCount, width, height, swapchain.format, swapchain.flags)) && TakeBackBuffers(device);
}

}  // namespace

namespace {

// Events to wait on, kept: one whose wait was given up is still to be signalled, so it isn't closed or lent again until
// its fence has got there.
struct WaitEvent
{
	HANDLE event;
	ID3D12Fence *fence;
	uint64_t value;
	bool lent;
};
WaitEvent s_events[64];
volatile int s_eventLock;

WaitEvent *TakeEvent(ID3D12Fence *fence, uint64_t value)
{
	Lock lock(&s_eventLock);
	for (WaitEvent &entry : s_events)
	{
		if (entry.lent || (entry.fence != nullptr && entry.fence->GetCompletedValue() < entry.value))
			continue;
		if (entry.event == nullptr)
			entry.event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
		if (entry.event == nullptr)
			return nullptr;
		if (entry.fence != fence)
		{
			if (entry.fence != nullptr)
				entry.fence->Release();
			fence->AddRef();
			entry.fence = fence;
		}
		entry.value = value;
		entry.lent = true;
		return &entry;
	}
	return nullptr;
}

void CloseEvents()
{
	Lock lock(&s_eventLock);
	for (WaitEvent &entry : s_events)
	{
		if (entry.event != nullptr)
			CloseHandle(entry.event);
		if (entry.fence != nullptr)
			entry.fence->Release();
		entry = {};
	}
}

}  // namespace

bool WaitForFence(ID3D12Fence *fence, uint64_t value, uint32_t milliseconds)
{
	if (fence->GetCompletedValue() >= value)
		return true;
	WaitEvent *const entry = TakeEvent(fence, value);
	if (entry == nullptr)
		return false;
	bool done = false;
	if (SUCCEEDED(fence->SetEventOnCompletion(value, entry->event)))
		// a signal left over from an earlier wait wakes this one early: once more, then
		while (WaitForSingleObject(entry->event, milliseconds) == 0 && !done)
			if ((done = fence->GetCompletedValue() >= value))
				break;
	Lock lock(&s_eventLock);
	entry->lent = false;
	return done;
}

ViewHandle TakeDescriptor(Device *device, DescriptorKind kind)
{
	DescriptorHeap &heap = device->descriptors[kind];
	Lock lock(&heap.lock);
	uint32_t index;
	if (heap.freeCount != 0)
		index = heap.free[--heap.freeCount];
	else if (heap.used < heap.size)
		index = heap.used++;
	else
		return 0;
	return static_cast<uint32_t>(kind) << DESCRIPTOR_KIND_SHIFT | index;
}

void ReturnDescriptor(const Device *device, ViewHandle view)
{
	if (view == 0)
		return;
	DescriptorHeap &heap = const_cast<Device *>(device)->descriptors[view >> DESCRIPTOR_KIND_SHIFT];
	Lock lock(&heap.lock);
	heap.free[heap.freeCount++] = view & DESCRIPTOR_INDEX;
}

bool CreateDevice(Device *device, const Host *host)
{
	memset(device, 0, sizeof(*device));
	device->host = *host;
	if (host->debug && host->getDebugInterface != nullptr)
	{
		// ID3D12Debug: EnableDebugLayer is its one method
		struct __declspec(uuid("344488b7-6846-474b-b989-f027448245e0")) __declspec(novtable) Debug : public IUnknown
		{
			virtual void STDMETHODCALLTYPE EnableDebugLayer() = 0;
		};
		Debug *debug = nullptr;
		if (SUCCEEDED(host->getDebugInterface(__uuidof(Debug), reinterpret_cast<void **>(&debug))))
		{
			debug->EnableDebugLayer();
			debug->Release();
		}
	}
	if (FAILED(host->createFactory(0, __uuidof(IDXGIFactory6), reinterpret_cast<void **>(&device->factory))))
		return Fail(device, "Direct3D 12: this Windows is too old (it needs Windows 10 version 1803 or later)");
	if (!ChooseAdapter(device))
		return Fail(device, "Direct3D 12: no graphics card here runs it");
	device->adapter->GetDesc1(&device->adapterDesc);
	if (FAILED(host->createDevice(device->adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void **>(&device->handle))))
		return Fail(device, "Direct3D 12: the device could not be made");
	device->handle->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &device->options, sizeof(device->options));
	BOOL tearing = FALSE;
	const UINT ALLOW_TEARING = 0;
	device->tearing = SUCCEEDED(device->factory->CheckFeatureSupport(ALLOW_TEARING, &tearing, sizeof(tearing))) && tearing;
	device->fullScreenExclusive = true;
	D3D12_COMMAND_QUEUE_DESC queue = {};
	queue.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	if (FAILED(device->handle->CreateCommandQueue(&queue, __uuidof(ID3D12CommandQueue), reinterpret_cast<void **>(&device->queue))) ||
	    FAILED(device->handle->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), reinterpret_cast<void **>(&device->fence))))
		return Fail(device, "Direct3D 12: the command queue could not be made");
	for (FrameSlot &slot : device->frames)
	{
		if (FAILED(device->handle->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), reinterpret_cast<void **>(&slot.allocator))))
			return Fail(device, "Direct3D 12: a command allocator could not be made");
	}
	if (!CreateList(device, device->frames[0].allocator, &device->begin) || !CreateList(device, device->frames[0].allocator, &device->end) ||
	    !CreateDescriptors(device, DESCRIPTOR_TEXTURE, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, TEXTURE_DESCRIPTORS, true) ||
	    !CreateDescriptors(device, DESCRIPTOR_SAMPLER, D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, 256, true) ||
	    !CreateDescriptors(device, DESCRIPTOR_COLOR, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 2048, false) ||
	    !CreateDescriptors(device, DESCRIPTOR_DEPTH, D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1024, false))
		return Fail(device, "Direct3D 12: the descriptor heaps could not be made");
	CreateLatency(device);
	return true;
}

void DestroyDevice(Device *device)
{
	if (device->queue != nullptr && device->fence != nullptr)
		WaitDeviceIdle(device);
	DestroyLatency(device);
	DestroySwapchain(device);
	CloseEvents();
	for (DescriptorHeap &heap : device->descriptors)
		Release(heap.heap);
	Release(device->begin);
	Release(device->end);
	for (FrameSlot &slot : device->frames)
		Release(slot.allocator);
	Release(device->fence);
	Release(device->queue);
	Release(device->handle);
	Release(device->adapter);
	Release(device->factory);
	memset(device, 0, sizeof(*device));
}

bool CreateSwapchain(Device *device, const SwapchainDesc *desc)
{
	Swapchain &swapchain = device->swapchain;
	const FullScreenRequest *request = static_cast<const FullScreenRequest *>(desc->next);
	device->exclusiveRequested = request != nullptr && request->exclusive;
	device->exclusiveRefused = false;
	swapchain.vsync = desc->vsync;
	if (swapchain.handle != nullptr)
	{
		if (!device->exclusiveRequested)
			ReleaseFullScreenExclusive(device);
		return ResizeBackBuffers(device, desc->width, desc->height);
	}
	swapchain.format = desc->hdrPeak > 0.0f ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;  // the latter the engine's own (R_SetupSwapChainDesc)
	swapchain.imageCount = MAX_SWAPCHAIN_IMAGES;
	swapchain.flags = (device->tearing ? DXGI_SWAP_CHAIN_TEARING : 0u) | DXGI_SWAP_CHAIN_WAITABLE | DXGI_SWAP_CHAIN_MODE_SWITCH;
	DXGI_SWAP_CHAIN_DESC1 info = {};
	info.Width = desc->width;
	info.Height = desc->height;
	info.Format = swapchain.format;
	info.SampleDesc.Count = 1;
	info.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	info.BufferCount = swapchain.imageCount;
	info.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	info.Flags = swapchain.flags;
	const HWND window = static_cast<HWND>(device->host.window);
	IUnknown *made = nullptr;
	HRESULT result = device->factory->CreateSwapChainForHwnd(device->queue, window, &info, nullptr, nullptr, &made);
	if (SUCCEEDED(result))
	{
		result = made->QueryInterface(__uuidof(IDXGISwapChain4), reinterpret_cast<void **>(&swapchain.handle));
		made->Release();
	}
	if (FAILED(result))
	{
		Message(device, "Direct3D 12: the swap chain could not be made");
		return false;
	}
	// the game switches to fullscreen and back itself (B0021, B0110)
	device->factory->MakeWindowAssociation(window, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
	swapchain.handle->SetMaximumFrameLatency(1);  // as in the Direct3D 11 build (P0005): at most one frame waits to be shown
	swapchain.ready = swapchain.handle->GetFrameLatencyWaitableObject();
	if (desc->hdrPeak > 0.0f)
	{
		swapchain.hdr = SetHdr10(swapchain.handle, desc->hdrPeak);
		if (!swapchain.hdr)
		{
			swapchain.format = DXGI_FORMAT_R8G8B8A8_UNORM;
			return ResizeBackBuffers(device, desc->width, desc->height);
		}
	}
	return TakeBackBuffers(device);
}

void DestroySwapchain(Device *device)
{
	Swapchain &swapchain = device->swapchain;
	if (swapchain.handle == nullptr)
		return;
	ReleaseFullScreenExclusive(device);  // a swap chain can't go while it has the display
	ReleaseBackBuffers(device);
	if (swapchain.ready != nullptr)
		CloseHandle(swapchain.ready);
	swapchain.handle->Release();
	swapchain = {};
}

bool AcquireFullScreenExclusive(Device *device)
{
	Swapchain &swapchain = device->swapchain;
	if (swapchain.handle == nullptr || !device->exclusiveRequested)
		return false;
	if (device->exclusiveHeld)
		return true;
	device->exclusiveHeld = SUCCEEDED(swapchain.handle->SetFullscreenState(TRUE, nullptr));
	device->exclusiveRefused = !device->exclusiveHeld;
	// a flip model's buffers must be made again after either change, before the next present
	swapchain.resize = swapchain.resize || device->exclusiveHeld;
	return device->exclusiveHeld;
}

void ReleaseFullScreenExclusive(Device *device)
{
	if (!device->exclusiveHeld)
		return;
	device->swapchain.handle->SetFullscreenState(FALSE, nullptr);
	device->swapchain.resize = true;
	device->exclusiveHeld = false;
}

void SubmitToQueue(const Device *device, uint32_t count, const Commands *commands, ID3D12Fence *fence, uint64_t value)
{
	Lock lock(&device->queueLock);
	device->queue->ExecuteCommandLists(count, reinterpret_cast<ID3D12CommandList *const *>(commands));
	device->queue->Signal(fence, value);
}

void WaitDeviceIdle(const Device *device)
{
	ID3D12Fence *fence = nullptr;
	if (FAILED(device->handle->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), reinterpret_cast<void **>(&fence))))
		return;
	{
		Lock lock(&device->queueLock);
		device->queue->Signal(fence, 1);
	}
	WaitForFence(fence, 1);
	fence->Release();
}

FrameStatus BeginFrame(Device *device, Commands *commands)
{
	Swapchain &swapchain = device->swapchain;
	*commands = nullptr;
	if (device->lost || swapchain.handle == nullptr)
		return FRAME_FAILED;
	if (swapchain.resize)
		return FRAME_OUT_OF_DATE;
	Latency &latency = device->latency;
	const double start = latency.now != nullptr ? latency.now() : 0;
	FrameSlot &slot = device->frames[device->frameNumber % FRAME_SLOTS];
	if (!WaitForFence(device->fence, slot.finished))
		return FRAME_FAILED;
	// the swap chain ready for another frame (a second at most: a window nobody sees may never say)
	if (!device->imageHeld && swapchain.ready != nullptr)
		WaitForSingleObject(swapchain.ready, 1000);
	if (latency.now != nullptr)
		latency.waited += latency.now() - start;
	if (FAILED(slot.allocator->Reset()))
		return FRAME_FAILED;
	if (!device->imageHeld)
		device->imageIndex = swapchain.handle->GetCurrentBackBufferIndex();
	// (a held image was never taken back to the presenting state)
	if (!device->imageHeld && !RecordBackBuffer(device, device->begin, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET))
		return FRAME_FAILED;
	device->recording = true;
	*commands = device->begin;
	return FRAME_OK;
}

FrameStatus EndFrame(Device *device, const Commands *commands, uint32_t commandCount, bool present)
{
	Swapchain &swapchain = device->swapchain;
	if (!device->recording || commandCount > FRAME_MAX_COMMAND_LISTS)
		return FRAME_FAILED;
	device->recording = false;
	Commands lists[FRAME_MAX_COMMAND_LISTS + 2];
	uint32_t count = 0;
	if (!device->imageHeld)
		lists[count++] = device->begin;
	for (uint32_t i = 0; i < commandCount; ++i)
		lists[count++] = commands[i];
	if (present)
	{
		if (!RecordBackBuffer(device, device->end, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT))
			return FRAME_FAILED;
		lists[count++] = device->end;
	}
	Latency &latency = device->latency;
	const uint64_t value = latency.submitted + 1;
	if (latency.drawn <= latency.presented)
		latency.drawn = 0;  // presented already (a frame drawn again): this one goes without a number
	LatencyMark(device, latency.drawn, LATENCY_SUBMIT_START);
	SubmitToQueue(device, count, lists, device->fence, value);
	LatencyMark(device, latency.drawn, LATENCY_SUBMIT_END);
	device->frames[device->frameNumber % FRAME_SLOTS].finished = value;
	++device->frameNumber;
	__atomic_store_n(&latency.submitted, value, __ATOMIC_RELEASE);
	if (latency.onSubmit != nullptr)
		latency.onSubmit();
	latency.waited = 0;
	device->imageHeld = !present;
	if (!present)
		return FRAME_OK;
	if (latency.drawn != 0)
		latency.presented = latency.drawn;
	LatencyMark(device, latency.drawn, LATENCY_PRESENT_START);
	if (latency.onPresent != nullptr)
		latency.onPresent(false);
	const UINT flags = !swapchain.vsync && device->tearing && !device->exclusiveHeld ? DXGI_PRESENT_TEARING : 0u;
	HRESULT result;
	{
		Lock lock(&device->queueLock);
		result = swapchain.handle->Present(swapchain.vsync ? 1 : 0, flags);
	}
	if (latency.onPresent != nullptr)
		latency.onPresent(true);
	LatencyMark(device, latency.drawn, LATENCY_PRESENT_END);
	latency.drawn = 0;
	if (FAILED(result))
	{
		if (FAILED(device->handle->GetDeviceRemovedReason()))
		{
			device->lost = true;
			Message(device, "Direct3D 12: the graphics driver stopped (the device was removed)");
			return FRAME_FAILED;
		}
		return FRAME_OUT_OF_DATE;
	}
	if (device->exclusiveHeld)
	{
		BOOL held = FALSE;
		if (SUCCEEDED(swapchain.handle->GetFullscreenState(&held, nullptr)) && !held)
		{
			// Windows took the display back (alt-tab)
			device->exclusiveHeld = false;
			swapchain.resize = true;
			return FRAME_FULLSCREEN_LOST;
		}
	}
	return FRAME_OK;
}

bool FrameFinished(const Device *device, uint32_t frame)
{
	const uint32_t age = device->frameNumber - frame;
	if (age == 0 || age > 0x80000000u)
		return false;
	// frames before the one in the other slot were waited for; this one's slot says what it signals
	return age > FRAME_SLOTS || device->fence->GetCompletedValue() >= device->frames[frame % FRAME_SLOTS].finished;
}

bool WaitFrame(Device *device, uint32_t frame)
{
	const uint32_t age = device->frameNumber - frame;
	if (age == 0 || age > 0x80000000u)
		return false;
	return age > FRAME_SLOTS || WaitForFence(device->fence, device->frames[frame % FRAME_SLOTS].finished);
}

bool LatencyWaitFinished(const Device *device, uint64_t count, uint64_t timeout)
{
	// (whole milliseconds, rounded up)
	return WaitForFence(device->fence, count, static_cast<uint32_t>((timeout + 999999) / 1000000));
}

// -- occlusion: the counters in a query heap, copied into memory the CPU reads as each is ended
struct OcclusionPool
{
	ID3D12QueryHeap *heap;
	ID3D12Resource *results;
	const uint64_t *mapped;
};

namespace {
OcclusionPool s_occlusion;  // the renderer has one (vk_query.h)
}

bool CreateOcclusionPool(Device *device, uint32_t count, OcclusionPool **pool)
{
	D3D12_QUERY_HEAP_DESC desc = {};
	desc.Type = D3D12_QUERY_HEAP_TYPE_OCCLUSION;
	desc.Count = count;
	D3D12_HEAP_PROPERTIES heap = {};
	heap.Type = D3D12_HEAP_TYPE_READBACK;
	D3D12_RESOURCE_DESC buffer = {};
	buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	buffer.Width = static_cast<uint64_t>(count) * 8;
	buffer.Height = buffer.DepthOrArraySize = buffer.MipLevels = 1;
	buffer.SampleDesc.Count = 1;
	buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	OcclusionPool &made = s_occlusion;
	void *mapped = nullptr;
	if (FAILED(device->handle->CreateQueryHeap(&desc, __uuidof(ID3D12QueryHeap), reinterpret_cast<void **>(&made.heap))) ||
	    FAILED(device->handle->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
	        __uuidof(ID3D12Resource), reinterpret_cast<void **>(&made.results))) ||
	    FAILED(made.results->Map(0, nullptr, &mapped)))
	{
		DestroyOcclusionPool(device, &made);
		return false;
	}
	made.mapped = static_cast<const uint64_t *>(mapped);
	*pool = &made;
	return true;
}

void DestroyOcclusionPool(Device *, OcclusionPool *pool)
{
	if (pool == nullptr)
		return;
	Release(pool->results);
	Release(pool->heap);
	*pool = {};
}

void BeginOcclusion(Device *, Commands commands, OcclusionPool *pool, uint32_t slot)
{
	commands->BeginQuery(pool->heap, D3D12_QUERY_TYPE_OCCLUSION, slot);
}

void EndOcclusion(Device *, Commands commands, OcclusionPool *pool, uint32_t slot)
{
	commands->EndQuery(pool->heap, D3D12_QUERY_TYPE_OCCLUSION, slot);
	commands->ResolveQueryData(pool->heap, D3D12_QUERY_TYPE_OCCLUSION, slot, 1, pool->results, static_cast<uint64_t>(slot) * 8);
}

bool ReadOcclusion(const Device *, OcclusionPool *pool, uint32_t slot, uint64_t *samples)
{
	*samples = pool->mapped[slot];  // the caller has seen the frame finish
	return true;
}

}  // namespace gfx
#endif  // T6_D3D12
