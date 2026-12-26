// Stand-ins for the vendors' libraries that dx_latency.cpp works with: each writes down the calls it gets. Built three
// times (test_latency.py), as nvapi64.dll (-DNVAPI), amdxc64.dll (-DAMD) and libxell.dll (-DXELL), from the vendors' own
// descriptions of their interfaces and not from the renderer's.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void (*s_log)(const char *);
static int s_refuse;
extern "C" __declspec(dllexport) void Record(void (*log)(const char *), int refuse) { s_log = log; s_refuse = refuse; }
template <class... Values> static void Log(const char *format, Values... values)
{
	char text[96];
	snprintf(text, sizeof(text), format, values...);
	if (s_log)
		s_log(text);
}

#if defined(NVAPI)
static uint32_t U32(const void *p, int at) { uint32_t v; memcpy(&v, static_cast<const char *>(p) + at, 4); return v; }
static uint64_t U64(const void *p, int at) { uint64_t v; memcpy(&v, static_cast<const char *>(p) + at, 8); return v; }
static uint8_t U8(const void *p, int at) { return static_cast<const uint8_t *>(p)[at]; }
static int Initialize() { return 0; }
static int GetSleepStatus(void *, void *p) { return s_refuse ? -104 : U32(p, 0) == (136u | 1u << 16) ? 0 : -9; }
static int SetSleepMode(void *, void *p)
{
	if (U32(p, 0) != (44u | 1u << 16))
		return Log("version? "), -9;
	Log("N%d%d,%u,%d ", U8(p, 4), U8(p, 5), U32(p, 8), U8(p, 12));
	return 0;
}
static int ReflexSleep(void *) { Log("Nsleep "); return 0; }
static int SetLatencyMarker(void *, void *p)
{
	if (U32(p, 0) != (88u | 1u << 16))
		return Log("version? "), -9;
	Log("N%llu:%u ", static_cast<unsigned long long>(U64(p, 8)), U32(p, 16));
	return 0;
}
extern "C" __declspec(dllexport) void *nvapi_QueryInterface(uint32_t id)
{
	switch (id)
	{
	case 0x0150E828: return reinterpret_cast<void *>(Initialize);
	case 0xAEF96CA1: return reinterpret_cast<void *>(GetSleepStatus);
	case 0xAC1CA9E0: return reinterpret_cast<void *>(SetSleepMode);
	case 0x852CD1D2: return reinterpret_cast<void *>(ReflexSleep);
	case 0xD9984C05: return reinterpret_cast<void *>(SetLatencyMarker);
	}
	return nullptr;
}
#elif defined(AMD)
struct Data { uint32_t size, version, mode; const char *control; uint32_t length, maxFps; };
struct Api : IUnknown
{
	HRESULT WINAPI QueryInterface(REFIID, void **) override { return E_NOINTERFACE; }
	ULONG WINAPI AddRef() override { return 2; }
	ULONG WINAPI Release() override { Log("Arelease "); return 0; }
	virtual HRESULT WINAPI UpdateAntiLagState(void *p)
	{
		const Data *data = static_cast<const Data *>(p);
		if (data == nullptr)
			return Log("Asleep "), S_OK;
		if (data->size != sizeof(Data) || data->version != 1 || data->control != nullptr || data->length != 0)
			return Log("data? "), E_INVALIDARG;
		Log("A%u,%u ", data->mode, data->maxFps);
		return s_refuse ? E_FAIL : S_OK;
	}
};
static Api s_api;
extern "C" __declspec(dllexport) HRESULT AmdExtD3DCreateInterface(IUnknown *, REFIID id, void **out)
{
	static const GUID wanted = {0x44085fbe, 0xe839, 0x40c5, {0xbf, 0x38, 0x0e, 0xbc, 0x5a, 0xb4, 0xd0, 0xa6}};
	if (memcmp(&id, &wanted, sizeof(wanted)))
		return E_NOINTERFACE;
	*out = &s_api;
	return S_OK;
}
#elif defined(XELL)
struct SleepParams { uint32_t minimumInterval; uint32_t lowLatency : 1, boost : 1, reserved : 30; };
static int s_context;
#define API extern "C" __declspec(dllexport) int
API xellD3D12CreateContext(void *device, void **context) { *context = &s_context; return device ? 0 : -1; }
API xellDestroyContext(void *context) { Log(context == &s_context ? "Xdestroy " : "context? "); return 0; }
API xellSetSleepMode(void *, const SleepParams *p) { Log("X%d%d,%u ", p->lowLatency, p->boost, p->minimumInterval); return 0; }
API xellSleep(void *, uint32_t frame) { Log("Xsleep%u ", frame); return 0; }
API xellAddMarkerData(void *, uint32_t frame, int marker) { Log("X%u:%d ", frame, marker); return 0; }
#endif
