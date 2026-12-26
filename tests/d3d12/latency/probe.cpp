// The renderer's side of the test: compiled as the game's build compiles dx_latency.cpp, with its headers (which don't go
// with the system's own), so everything of the C library comes from main.cpp.
#include "enhanced/gfx_dx12/dx_device.h"

#include <string.h>

using namespace gfx;

extern "C" void Print(const char *text);
extern "C" void LoadVendor(const char *name, int refuse);  // refuse: the library is there and says it can't
extern "C" void ClearCalls();
extern "C" int CallsAre(const char *expected);

namespace {

int s_failures;
int s_waits;

void Check(bool ok, const char *what)
{
	Print(ok ? "ok     " : "FAILED ");
	Print(what);
	Print("\n");
	s_failures += !ok;
}

void Calls(const char *expected, const char *what)
{
	Check(CallsAre(expected) != 0, what);
	ClearCalls();
}

Device *NewDevice(uint32_t vendor)
{
	static Device device;
	memset(&device, 0, sizeof(device));
	device.handle = reinterpret_cast<ID3D12Device *>(&device);  // (the stand-ins don't look at it)
	device.adapterDesc.VendorId = vendor;
	CreateLatency(&device);
	return &device;
}

bool Has(const Device *device, const char *modes)
{
	for (uint32_t mode = 0; mode < LATENCY_MODES; ++mode)
		if (LatencyHas(device, mode) != (modes[mode] == '1'))
			return false;
	return !LatencyHas(device, LATENCY_MODES);
}

// a game frame's calls, as r_latency.cpp and EndFrame make them
void Frame(Device *device, uint64_t frame)
{
	LatencySleep(device, frame);
	static const LatencyMarker ORDER[] = {LATENCY_SIMULATION_START, LATENCY_INPUT_SAMPLE, LATENCY_SIMULATION_END, LATENCY_SUBMIT_START, LATENCY_SUBMIT_END, LATENCY_PRESENT_START, LATENCY_PRESENT_END};
	for (LatencyMarker marker : ORDER)
		LatencyMark(device, frame, marker);
}

}  // namespace

namespace gfx {
bool LatencyWaitFinished(const Device *, uint64_t, uint64_t)
{
	++s_waits;
	return true;
}
}  // namespace gfx

extern "C" int Probe()
{
	Device *device = NewDevice(0x10DE);
	Check(Has(device, "110000"), "no vendor's library: off and the built-in mode");
	LatencySetMode(device, LATENCY_REFLEX);
	LatencySetMode(device, LATENCY_XELL);
	Check(device->latency.mode == LATENCY_OFF, "a mode that isn't there can't be set");
	Frame(device, 1);
	DestroyLatency(device);
	Calls("", "and nothing is called");

	device = NewDevice(0x8086);
	Check(Has(device, "110001"), "an Intel GPU: XeLL, loaded from the game's folder");
	LoadVendor("libxell.dll", 0);
	LatencySetMode(device, LATENCY_XELL);
	Check(s_waits == 1, "the GPU is done before XeLL's mode changes");
	LatencySetMode(device, LATENCY_XELL);
	Calls("X10,0 ", "XeLL on, once");
	Frame(device, 7);
	Calls("Xsleep7 X7:0 X7:6 X7:1 X7:2 X7:3 X7:4 X7:5 ", "XeLL's frame: the sleep with its number first, then the markers");
	LatencyMark(device, 0, LATENCY_PRESENT_START);
	Calls("", "a present that isn't a game frame's has no marker");
	LatencySetMode(device, LATENCY_BUILT_IN);
	Check(s_waits == 2, "the GPU is done again");
	Frame(device, 8);
	Calls("X00,0 ", "the built-in mode turns XeLL off and calls it no more");
	DestroyLatency(device);
	Calls("Xdestroy ", "XeLL's context goes with the device");

	device = NewDevice(0x10DE);
	Check(Has(device, "110000"), "XeLL's library on another vendor's GPU isn't used");
	DestroyLatency(device);

	LoadVendor("nvapi64.dll", 1);
	device = NewDevice(0x10DE);
	Check(Has(device, "110000"), "an NVIDIA driver that has no Reflex for this GPU");
	DestroyLatency(device);
	LoadVendor("nvapi64.dll", 0);
	device = NewDevice(0x10DE);
	Check(Has(device, "111100"), "Reflex and Reflex + Boost");
	LatencySetMode(device, LATENCY_REFLEX);
	Frame(device, 0x100000002ull);
	Calls("N10,0,1 Nsleep N4294967298:0 N4294967298:6 N4294967298:1 N4294967298:2 N4294967298:3 N4294967298:4 N4294967298:5 ", "Reflex's frame");
	LatencySetMode(device, LATENCY_REFLEX_BOOST);
	Calls("N11,0,1 ", "Boost");
	DestroyLatency(device);
	Calls("N00,0,1 ", "off at the end");

	LoadVendor("amdxc64.dll", 1);
	device = NewDevice(0x1002);
	Check(!LatencyHas(device, LATENCY_ANTI_LAG), "an AMD driver that says no to Anti-Lag 2");
	Calls("A2,0 Arelease ", "it was asked, and let go");
	DestroyLatency(device);
	LoadVendor("amdxc64.dll", 0);
	device = NewDevice(0x1002);
	Check(LatencyHas(device, LATENCY_ANTI_LAG), "Anti-Lag 2");
	ClearCalls();
	LatencySetMode(device, LATENCY_ANTI_LAG);
	Frame(device, 3);
	Calls("A1,0 Asleep ", "Anti-Lag 2's frame: one call, before the input");
	LatencySetMode(device, LATENCY_REFLEX);
	Calls("A2,0 N10,0,1 ", "from one to the other: the old one off first");
	LatencySetMode(device, LATENCY_ANTI_LAG);
	Calls("N00,0,1 A1,0 ", "and back");
	DestroyLatency(device);
	Calls("A2,0 Arelease ", "off and let go at the end");
	return s_failures;
}
