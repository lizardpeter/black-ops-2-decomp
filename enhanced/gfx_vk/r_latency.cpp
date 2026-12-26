// enhanced/gfx_vk/r_latency.cpp: the low latency modes around the game's frame (P0166; docs/low-latency.md): the dvars, the
// wait at the start of each main-thread frame, and the built-in mode's clockwork (enhanced/frame_pacer.h).
//
// The main thread waits here after the frame cap's wait and after the render thread has finished drawing the last frame,
// just before Com_FrameClient reads the keys and the mouse. The wait is the vendor's (vk_latency.h) or, in the built-in
// mode, until the moment this frame would reach the GPU just as it runs out of work.
// A frame's number goes with it from here (R_VkFrameStart) through the hand-off (R_VkFrameHandedOver) to the render
// thread's submission and present (R_VkFrameDrawn).
#if defined(T6_STORE) && defined(T6_EXPLICIT)
#define T6_SOURCE "gfx_d3d/r_latency.cpp"
#include "enhanced/gfx_vk/r_latency.h"
#include "enhanced/camera_latch.h"
#include "enhanced/frame_pacer.h"
#include "enhanced/gfx_vk/vk_lock.h"
#include "enhanced/gfx_vk/vk_renderer.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

#include <windows.h>

const dvar_t *r_lateLatch;
static const dvar_t *r_lowLatency;
static const dvar_t *r_lowLatencyModes;
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);  // 14046CA30

namespace {

unsigned long long s_frame;                 // the main thread's frame
volatile unsigned long long s_handed;       // the last frame handed to the render thread
volatile unsigned long long s_submitted;    // the last frame submitted
volatile long long s_handedAt;              // when (microseconds)
double s_waitBegan;                         // the main thread's wait at the hand-off
unsigned s_reported = ~0u;                  // the mode t6_vulkan.log was last told

long long Counter()
{
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return now.QuadPart;
}

double Microseconds()
{
	static double perTick;
	if (perTick == 0.0)
	{
		LARGE_INTEGER frequency;
		QueryPerformanceFrequency(&frequency);
		perTick = 1000000.0 / static_cast<double>(frequency.QuadPart);
	}
	return static_cast<double>(Counter()) * perTick;
}

// ---- the built-in mode ------------------------------------------------------------------------------------------------

// The pacer is told of submissions by the render thread and of finished frames by a thread that waits for them, and
// asked by the main thread.
struct BuiltIn
{
	volatile int lock;
	FramePacer pacer;
	double starts[16];             // by frame number, moved on by what the main thread then waited
	bool tracking;                 // the mode is on, and the pacer up to date
	unsigned generation;           // counts the times tracking started
	unsigned long long finished;   // submissions the pacer has been told are finished (Latency::submitted's count)
	HANDLE submitted;              // set at each submission
	HANDLE thread;
	volatile bool stop;
};
BuiltIn s_builtIn;

void OnSubmit()  // the render thread
{
	gfx::Latency &latency = gfx::g_renderer->device.latency;
	const unsigned long long frame = latency.drawn;
	const double now = Microseconds();
	gfx::AcquireLock(&s_builtIn.lock);
	if (latency.mode != gfx::LATENCY_BUILT_IN)
		s_builtIn.tracking = false;
	else
	{
		if (!s_builtIn.tracking)
		{
			s_builtIn.tracking = true;
			++s_builtIn.generation;
			s_builtIn.pacer = {};
			s_builtIn.finished = latency.submitted - 1;
		}
		s_builtIn.pacer.Submitted(now, frame != 0 ? now - s_builtIn.starts[frame % 16] - latency.waited : 0.0);
	}
	gfx::ReleaseLock(&s_builtIn.lock);
	if (frame != 0)
		s_submitted = frame;
	if (s_builtIn.submitted != nullptr)
		SetEvent(s_builtIn.submitted);
}

void OnPresent(bool returned)  // the render thread
{
	const double now = Microseconds();
	gfx::AcquireLock(&s_builtIn.lock);
	if (returned)
		s_builtIn.pacer.PresentReturned(now);
	else
		s_builtIn.pacer.PresentStarts(now);
	gfx::ReleaseLock(&s_builtIn.lock);
}

DWORD WINAPI WatchFinished(void *)
{
	const gfx::Device *device = &gfx::g_renderer->device;
	while (!s_builtIn.stop)
	{
		gfx::AcquireLock(&s_builtIn.lock);
		const unsigned generation = s_builtIn.generation;
		const unsigned long long next = s_builtIn.finished + 1;
		const bool wait = s_builtIn.tracking && next <= device->latency.submitted;
		gfx::ReleaseLock(&s_builtIn.lock);
		if (!wait)
		{
			WaitForSingleObject(s_builtIn.submitted, 100);
			continue;
		}
		if (!gfx::LatencyWaitFinished(device, next, 100000000))  // a tenth of a second, then look at `stop` again
			continue;
		const double now = Microseconds();
		gfx::AcquireLock(&s_builtIn.lock);
		if (s_builtIn.tracking && s_builtIn.generation == generation)
		{
			s_builtIn.pacer.Finished(now);
			s_builtIn.finished = next;
		}
		gfx::ReleaseLock(&s_builtIn.lock);
	}
	return 0;
}

double NextStart(double now)
{
	gfx::AcquireLock(&s_builtIn.lock);
	double start = now;
	if (s_builtIn.tracking)
	{
		// a frame handed over is on its way to the GPU unless the render thread kept it (one drawn without a present)
		const bool coming = s_handed != s_submitted && now - static_cast<double>(s_handedAt) < 250000.0;
		start = s_builtIn.pacer.NextStart(now, coming ? 1 : 0);
	}
	gfx::ReleaseLock(&s_builtIn.lock);
	return start;
}

// Waits until the pacer's moment, which moves as frames finish: asked again at least every half millisecond.
void WaitForStart()
{
	static HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
	const double give = Microseconds() + 250000.0;  // no frame waits longer than this, whatever the pacer says
	for (;;)
	{
		const double now = Microseconds();
		const double wait = NextStart(now) - now;
		if (wait <= 0.0 || now >= give)
			return;
		if (wait > 600.0 && timer != nullptr)
		{
			LARGE_INTEGER due;
			due.QuadPart = -static_cast<long long>((wait > 1100.0 ? 500.0 : wait - 600.0) * 10.0) - 1;  // relative, 100 ns
			if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
			{
				WaitForSingleObject(timer, 2);
				continue;
			}
		}
		// the last bit, finer than a timer
		for (int i = 0; i < 32; ++i)
			__builtin_ia32_pause();
	}
}

// ---- the mode -----------------------------------------------------------------------------------------------------------

// r_lowLatency as a mode this GPU has. Automatic is the vendor's own where there is one; so is asking for one the GPU
// doesn't have (a config from another machine).
unsigned WantedMode(const gfx::Device *device)
{
	const int wanted = r_lowLatency ? Dvar_GetInt(r_lowLatency) : 0;
	if (wanted >= 0 && gfx::LatencyHas(device, static_cast<unsigned>(wanted)))
		return static_cast<unsigned>(wanted);
	if (gfx::LatencyHas(device, gfx::LATENCY_REFLEX))
		return gfx::LATENCY_REFLEX;
	if (gfx::LatencyHas(device, gfx::LATENCY_ANTI_LAG))
		return gfx::LATENCY_ANTI_LAG;
	if (gfx::LatencyHas(device, gfx::LATENCY_XELL))
		return gfx::LATENCY_XELL;
	return gfx::LATENCY_BUILT_IN;
}

}  // namespace

void R_VkInitLatency()
{
	gfx::Renderer *renderer = gfx::g_renderer;
	r_lateLatch = _Dvar_RegisterInt("r_lateLatch", CAMERA_LATCH_GPU, CAMERA_LATCH_OFF, CAMERA_LATCH_GPU, 1,
	                                "Turn the camera by the mouse's latest movement after the frame was built: 0 off, 1 "
	                                "by the CPU as the frame is submitted, 2 by the GPU as it starts drawing the scene");
	r_lowLatency = _Dvar_RegisterInt("r_lowLatency", -1, -1, gfx::LATENCY_MODES - 1, 1,
	                                 "Keep frames from waiting in the GPU's queue: -1 the best this GPU has, 0 off, 1 "
	                                 "built-in (any GPU), 2 NVIDIA Reflex, 3 NVIDIA Reflex + Boost, 4 AMD Radeon Anti-Lag 2, 5 Intel Xe Low Latency");
	// what the menu offers: each mode this GPU has, by its number
	char modes[2 * gfx::LATENCY_MODES + 1];
	int length = 0;
	for (unsigned mode = 0; mode < gfx::LATENCY_MODES; ++mode)
		if (gfx::LatencyHas(&renderer->device, mode))
		{
			modes[length++] = static_cast<char>('0' + mode);
			modes[length++] = ' ';
		}
	modes[length] = 0;
	r_lowLatencyModes = _Dvar_RegisterString("r_lowLatencyModes", modes, 0);
	DvarValue value;
	value.string = modes;  // copied
	Dvar_SetVariant(const_cast<dvar_t *>(r_lowLatencyModes), value, DVAR_SOURCE_INTERNAL);  // (a value from a config, or from another GPU before a restart)
	s_reported = ~0u;
	s_builtIn.tracking = false;
	s_builtIn.stop = false;
	renderer->device.latency.onSubmit = OnSubmit;
	renderer->device.latency.onPresent = OnPresent;
	renderer->device.latency.now = Microseconds;
	if (s_builtIn.submitted == nullptr)
		s_builtIn.submitted = CreateEventA(nullptr, FALSE, FALSE, nullptr);
	s_builtIn.thread = CreateThread(nullptr, 0, WatchFinished, nullptr, 0, nullptr);
	if (s_builtIn.thread != nullptr)
		SetThreadPriority(s_builtIn.thread, THREAD_PRIORITY_HIGHEST);  // it mostly sleeps, and times what woke it
	renderer->latch.mouseNow = CameraLatch_MouseNow;
	CameraLatch_SetLive(gfx::LatchLive(&renderer->latch));
}

void R_VkShutdownLatency()
{
	CameraLatch_SetLive(nullptr);
	if (s_builtIn.thread != nullptr)
	{
		s_builtIn.stop = true;
		SetEvent(s_builtIn.submitted);
		WaitForSingleObject(s_builtIn.thread, INFINITE);  // a tenth of a second at most
		CloseHandle(s_builtIn.thread);
		s_builtIn.thread = nullptr;
	}
}

void R_VkFrameStart()
{
	gfx::Renderer *renderer = gfx::g_renderer;
	++s_frame;
	if (renderer == nullptr)
		return;
	gfx::Device *device = &renderer->device;
	const unsigned mode = WantedMode(device);
	gfx::LatencySetMode(device, mode);
	if (mode != s_reported)
	{
		static const char *const names[gfx::LATENCY_MODES] = {"off", "built-in", "NVIDIA Reflex", "NVIDIA Reflex + Boost", "AMD Radeon Anti-Lag 2", "Intel Xe Low Latency"};
		s_reported = mode;
		R_VkLogLine("low latency mode: ", names[mode]);
	}
	if (mode == gfx::LATENCY_BUILT_IN)
		WaitForStart();
	else
		gfx::LatencySleep(device, s_frame);
	s_builtIn.starts[s_frame % 16] = Microseconds();
	gfx::LatencyMark(device, s_frame, gfx::LATENCY_SIMULATION_START);
	gfx::LatencyMark(device, s_frame, gfx::LATENCY_INPUT_SAMPLE);  // Com_FrameClient reads it next
}

void R_VkHandOffWaits(bool over)
{
	const double now = Microseconds();
	if (over)
		s_builtIn.starts[s_frame % 16] += now - s_waitBegan;
	else
		s_waitBegan = now;
}

void R_VkFrameHandedOver()
{
	if (gfx::g_renderer != nullptr)
		gfx::LatencyMark(&gfx::g_renderer->device, s_frame, gfx::LATENCY_SIMULATION_END);
	const double now = Microseconds();
	if (s_handed != s_frame)  // (a loading screen hands over several pictures in one of the game's frames)
	{
		gfx::AcquireLock(&s_builtIn.lock);
		s_builtIn.pacer.HandedOver(now - s_builtIn.starts[s_frame % 16]);
		gfx::ReleaseLock(&s_builtIn.lock);
	}
	s_handedAt = static_cast<long long>(now);
	s_handed = s_frame;
}

void R_VkFrameDrawn()
{
	if (gfx::g_renderer != nullptr)
		gfx::g_renderer->device.latency.drawn = s_handed;
}
#endif
