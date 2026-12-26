// enhanced/gfx_dx12/dx_latency.cpp: NVIDIA Reflex, AMD Radeon Anti-Lag 2 and Intel Xe Low Latency in the Direct3D 12
// renderer (dx_device.h; docs/low-latency.md). The structures and numbers are those of the vendors' public SDKs: NVAPI
// (nvapi.h, nvapi_interface.h), the Anti-Lag 2 SDK (ffx_antilag2_dx12.h) and XeLL (xell.h, xell_d3d12.h).
//
// Each is looked for once, and asked whether it works on this device; a machine without it goes on without. The calls
// belong to the device, not the swap chain, so a new one changes nothing here.
#ifdef T6_D3D12
#include "enhanced/gfx_dx12/dx_device.h"

#include <string.h>

namespace gfx {

struct NvSleepMode  // NV_SET_SLEEP_MODE_PARAMS_V1
{
	uint32_t version;
	uint8_t lowLatency, boost;
	uint32_t minimumInterval;    // microseconds; 0: no limit (the game's own frame cap comes before the sleep)
	uint8_t useMarkers;          // the markers are sent, so the driver may work from them
	uint8_t useMinQueueTime;
	uint8_t reserved[30];
};
static_assert(sizeof(NvSleepMode) == 44, "NV_SET_SLEEP_MODE_PARAMS_V1");

struct NvLatencyMarker  // NV_LATENCY_MARKER_PARAMS_V1
{
	uint32_t version;
	uint64_t frame;
	uint32_t marker;
	uint64_t reserved0;
	uint8_t reserved[56];
};
static_assert(sizeof(NvLatencyMarker) == 88, "NV_LATENCY_MARKER_PARAMS_V1");

struct XellSleepMode  // xell_sleep_params_t
{
	uint32_t minimumInterval;
	uint32_t flags;  // bit 0: low latency on
};

struct AntiLagApi : public IUnknown  // IAmdExtAntiLagApi
{
	virtual HRESULT STDMETHODCALLTYPE UpdateAntiLagState(void *data) = 0;
};

namespace {

struct NvSleepStatus  // NV_GET_SLEEP_STATUS_PARAMS_V1
{
	uint32_t version;
	uint8_t lowLatency, fullscreenVrr, controlPanelVsync;
	uint32_t sleepInterval;
	uint8_t gameSleeps, independentFlip, frameGeneration, dynamicFrameGeneration;
	uint32_t frameGenerationTarget;
	uint8_t reserved[114];
};
static_assert(sizeof(NvSleepStatus) == 136, "NV_GET_SLEEP_STATUS_PARAMS_V1");

struct AntiLagState  // APIData_v1
{
	uint32_t size, version;
	uint32_t mode;             // 1 on, 2 off
	const char *control;
	uint32_t controlLength;
	uint32_t maxFps;
};
static_assert(sizeof(AntiLagState) == 32, "APIData_v1");

// NVAPI's functions by the numbers its own library asks for them with (nvapi_interface.h)
enum : uint32_t
{
	NV_INITIALIZE = 0x0150E828,
	NV_GET_SLEEP_STATUS = 0xAEF96CA1,
	NV_SET_SLEEP_MODE = 0xAC1CA9E0,
	NV_SLEEP = 0x852CD1D2,
	NV_SET_LATENCY_MARKER = 0xD9984C05,
};

const GUID ANTI_LAG_IID = {0x44085fbe, 0xe839, 0x40c5, {0xbf, 0x38, 0x0e, 0xbc, 0x5a, 0xb4, 0xd0, 0xa6}};

template <class Structure>
void Version1(Structure *structure)
{
	memset(structure, 0, sizeof(*structure));
	structure->version = static_cast<uint32_t>(sizeof(*structure)) | 1u << 16;
}

template <class Function>
Function Find(HMODULE module, const char *name)
{
	return module != nullptr ? reinterpret_cast<Function>(reinterpret_cast<void *>(GetProcAddress(module, name))) : nullptr;
}

bool IsReflex(uint32_t mode)
{
	return mode == LATENCY_REFLEX || mode == LATENCY_REFLEX_BOOST;
}

void FindReflex(Device *device)
{
	Latency &latency = device->latency;
	HMODULE nvapi = GetModuleHandleA("nvapi64.dll");
	if (nvapi == nullptr)
		nvapi = LoadLibraryExA("nvapi64.dll", nullptr, 0x800 /* LOAD_LIBRARY_SEARCH_SYSTEM32 */);
	const auto query = Find<void *(__cdecl *)(uint32_t)>(nvapi, "nvapi_QueryInterface");
	if (query == nullptr)
		return;
	const auto initialize = reinterpret_cast<int32_t (__cdecl *)()>(query(NV_INITIALIZE));
	const auto getStatus = reinterpret_cast<int32_t (__cdecl *)(IUnknown *, NvSleepStatus *)>(query(NV_GET_SLEEP_STATUS));
	const auto setMode = reinterpret_cast<int32_t (__cdecl *)(IUnknown *, NvSleepMode *)>(query(NV_SET_SLEEP_MODE));
	const auto sleep = reinterpret_cast<int32_t (__cdecl *)(IUnknown *)>(query(NV_SLEEP));
	const auto mark = reinterpret_cast<int32_t (__cdecl *)(IUnknown *, NvLatencyMarker *)>(query(NV_SET_LATENCY_MARKER));
	if (initialize == nullptr || getStatus == nullptr || setMode == nullptr || sleep == nullptr || mark == nullptr || initialize() != 0)
		return;
	NvSleepStatus status;
	Version1(&status);
	if (getStatus(device->handle, &status) != 0)  // another vendor's device, a GPU or a driver without Reflex
		return;
	latency.reflex.SetSleepMode = setMode;
	latency.reflex.Sleep = sleep;
	latency.reflex.SetLatencyMarker = mark;
}

void SetAntiLag(AntiLagApi *api, bool on)
{
	AntiLagState state = {};
	state.size = sizeof(state);
	state.version = 1;
	state.mode = on ? 1 : 2;
	api->UpdateAntiLagState(&state);
}

void FindAntiLag(Device *device)
{
	// (the driver has loaded it with the device, or it isn't AMD's)
	const auto create = Find<HRESULT (__cdecl *)(IUnknown *, REFIID, void **)>(GetModuleHandleA("amdxc64.dll"), "AmdExtD3DCreateInterface");
	AntiLagApi *api = nullptr;
	if (create == nullptr || create(device->handle, ANTI_LAG_IID, reinterpret_cast<void **>(&api)) != 0 || api == nullptr)
		return;
	AntiLagState state = {};
	state.size = sizeof(state);
	state.version = 1;
	state.mode = 2;
	if (api->UpdateAntiLagState(&state) != 0)  // the driver says no
	{
		api->Release();
		return;
	}
	device->latency.antiLag = api;
}

void FindXell(Device *device)
{
	// On another vendor's GPU XeLL works only with Intel's frame generation, and must not be used without it
	// (Intel's developer guide, "Cross-vendor support").
	if (device->adapterDesc.VendorId != 0x8086)
		return;
	HMODULE library = GetModuleHandleA("libxell.dll");
	if (library == nullptr)
	{
		// the game's own folder and no other
		char path[260 + 16];
		const DWORD length = GetModuleFileNameA(nullptr, path, 260);
		DWORD name = length < 260 ? length : 0;
		while (name != 0 && path[name - 1] != '\\')
			--name;
		if (name == 0)
			return;
		memcpy(path + name, "libxell.dll", sizeof("libxell.dll"));
		library = LoadLibraryExA(path, nullptr, 0x100 | 0x800 /* its own folder and System32, for what it needs */);
	}
	auto &xell = device->latency.xell;
	const auto create = Find<int32_t (__cdecl *)(ID3D12Device *, XellContext **)>(library, "xellD3D12CreateContext");
	xell.DestroyContext = Find<int32_t (__cdecl *)(XellContext *)>(library, "xellDestroyContext");
	xell.SetSleepMode = Find<int32_t (__cdecl *)(XellContext *, const XellSleepMode *)>(library, "xellSetSleepMode");
	xell.Sleep = Find<int32_t (__cdecl *)(XellContext *, uint32_t)>(library, "xellSleep");
	xell.AddMarkerData = Find<int32_t (__cdecl *)(XellContext *, uint32_t, int32_t)>(library, "xellAddMarkerData");
	if (create == nullptr || xell.DestroyContext == nullptr || xell.SetSleepMode == nullptr || xell.Sleep == nullptr || xell.AddMarkerData == nullptr ||
	    create(device->handle, &xell.context) != 0)
		xell.context = nullptr;
}

void ApplyReflex(Device *device, uint32_t mode)
{
	NvSleepMode sleep;
	Version1(&sleep);
	sleep.lowLatency = IsReflex(mode);
	sleep.boost = mode == LATENCY_REFLEX_BOOST;
	sleep.useMarkers = 1;
	device->latency.reflex.SetSleepMode(device->handle, &sleep);
}

void ApplyXell(Device *device, bool on)
{
	// Intel: "any GPU activity is finished before xellSetSleepMode is called"
	LatencyWaitFinished(device, device->latency.submitted, 1000000000);
	const XellSleepMode sleep = {0, on ? 1u : 0u};
	device->latency.xell.SetSleepMode(device->latency.xell.context, &sleep);
}

}  // namespace

void CreateLatency(Device *device)
{
	FindReflex(device);
	FindAntiLag(device);
	FindXell(device);
}

void DestroyLatency(Device *device)
{
	Latency &latency = device->latency;
	if (IsReflex(latency.mode))
		ApplyReflex(device, LATENCY_OFF);
	if (latency.antiLag != nullptr)
	{
		if (latency.mode == LATENCY_ANTI_LAG)
			SetAntiLag(latency.antiLag, false);
		latency.antiLag->Release();
	}
	if (latency.xell.context != nullptr)
		latency.xell.DestroyContext(latency.xell.context);
	memset(&latency, 0, sizeof(latency));
}

bool LatencyHas(const Device *device, uint32_t mode)
{
	switch (mode)
	{
	case LATENCY_OFF:
	case LATENCY_BUILT_IN: return true;
	case LATENCY_REFLEX:
	case LATENCY_REFLEX_BOOST: return device->latency.reflex.Sleep != nullptr;
	case LATENCY_ANTI_LAG: return device->latency.antiLag != nullptr;
	case LATENCY_XELL: return device->latency.xell.context != nullptr;
	default: return false;
	}
}

void LatencySetMode(Device *device, uint32_t mode)
{
	Latency &latency = device->latency;
	const uint32_t before = latency.mode;
	if (before == mode || !LatencyHas(device, mode))
		return;
	// the old one's off before the new one's on: two at once would each wait
	if (before == LATENCY_ANTI_LAG)
		SetAntiLag(latency.antiLag, false);
	if (before == LATENCY_XELL)
		ApplyXell(device, false);
	if (IsReflex(before) || IsReflex(mode))
		ApplyReflex(device, mode);
	if (mode == LATENCY_ANTI_LAG)
		SetAntiLag(latency.antiLag, true);
	if (mode == LATENCY_XELL)
		ApplyXell(device, true);
	latency.mode = mode;
}

void LatencySleep(Device *device, uint64_t frame)
{
	const Latency &latency = device->latency;
	if (IsReflex(latency.mode))
		latency.reflex.Sleep(device->handle);
	else if (latency.mode == LATENCY_ANTI_LAG)
		latency.antiLag->UpdateAntiLagState(nullptr);
	else if (latency.mode == LATENCY_XELL)
		latency.xell.Sleep(latency.xell.context, static_cast<uint32_t>(frame));
}

void LatencyMark(Device *device, uint64_t frame, LatencyMarker marker)
{
	const Latency &latency = device->latency;
	if (frame == 0)
		return;
	if (IsReflex(latency.mode))
	{
		NvLatencyMarker mark;
		Version1(&mark);
		mark.frame = frame;
		mark.marker = marker;
		latency.reflex.SetLatencyMarker(device->handle, &mark);
	}
	else if (latency.mode == LATENCY_XELL)
		latency.xell.AddMarkerData(latency.xell.context, static_cast<uint32_t>(frame), static_cast<int32_t>(marker));
}

}  // namespace gfx
#endif  // T6_D3D12
