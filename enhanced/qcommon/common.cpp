// enhanced/qcommon/common.cpp: the frame cap to the microsecond, waited for precisely (P0006; B0026).
//
// Replaces Com_Frame_Try_Block_Function's wait (src: Com_FrameWait). The original waits for 1000 / com_maxfps whole
// milliseconds since the last frame, polling with Sleep(1): 144 runs at 166 fps, 240 at 250, and each frame can end up
// to a millisecond or more late. Here:
// - frames start on a cadence of exactly 1 / com_maxfps seconds on the performance counter (the server's
//   sv_clientFpsLimit still caps it): 144 is 144. A frame that falls more than a frame behind starts the cadence again
//   from now instead of hurrying to catch up;
// - the wait sleeps on a high-resolution waitable timer and finishes with a short spin, so it ends within a few
//   microseconds of its deadline, without a busy CPU for most of it;
// - the event loop still runs at least once a millisecond while waiting, as before, and once more when it ends;
// - by default the millisecond clock must advance. Optional subframes use the same
//   display and renderer waits without advancing the simulation or its averaging history.
// P0007: before the client's second event loop (keys) and its screen (mouse, commands), the frame waits until the
// display has room for it (R_WaitForFrameLatency, enhanced/gfx_d3d/r_init.cpp), so its input is read as late as the
// queue allows rather than up to a frame early.
// P0009: before that, unless r_renderOverlap is set, the frame waits until the render thread has finished the last
// frame (Sys_WaitRenderer, the wait the original makes only when it hands the next frame over), so only one frame is
// on the CPU at a time (enhanced/qcommon/frame_timing.cpp); the frame's stages are timed for com_frameTiming.
// B0904: avoid signed clock and history rollover at the frame boundary. Store build only.
#ifdef T6_STORE
#define T6_SOURCE "qcommon/common.cpp"

#include "enhanced/renderer_choice.h"
#include "enhanced/dxgi_flip.h"
#include "enhanced/frame_timing.h"
#include "enhanced/gfx_vk/r_latency.h"
#include "enhanced/custom_games.h"
#include "enhanced/enhanced_config.h"
#include "enhanced/live_offline_name.h"
#include "enhanced/live_unlock_all.h"

#include "client/client.h"
#include "qcommon/qcommon.h"
#include "qcommon/threads.h"
#include "t6_static.h"
#include "win32/win_shared.h"

#ifndef T6_STORE_SP
#include "demo/demo.h"
#include "enhanced/fixed_movement.h"
#endif
#include "universal/dvar.h"
#include <windows.h>

T6_STATIC int com_lastFrameIndex T6_AT("", "com_lastFrameIndex");
extern int store_14226A120;
void sub_1403A2FF0(LocalClientNum_t localClientNum);
void Com_EventLoop();
int Com_FrameMaxFps();
bool Com_FrameAfterWait(LocalClientNum_t localClientNum, int minMsec, int index, int msec, int *clientMsec);

static long long s_qpcFrequency;    // performance counter ticks per second (0 until the first frame)
static long long s_nextFrame;       // the counter when the next frame may start
static HANDLE s_frameTimer;         // a high-resolution waitable timer, or 0 (then spin)

static const dvar_t *com_busyWait;

static long long Com_Qpc()
{
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return now.QuadPart;
}

// Keep the hybrid limiter's existing relative spin. In the comparison mode,
// spin to the sampled deadline. Keep pumping events in both modes. Busy waiting affects only the CPU limiter, never GPU queue waits.
static void Com_SleepTicks(long long sampled, long long ticks, bool busy)
{
	const long long spin = s_qpcFrequency / 2000;
	if (!busy && s_frameTimer && ticks > spin)
	{
		LARGE_INTEGER due;
		due.QuadPart = -((ticks - spin) * 10000000 / s_qpcFrequency);
		if (due.QuadPart < 0 && SetWaitableTimer(s_frameTimer, &due, 0, 0, 0, FALSE))
		{
			WaitForSingleObject(s_frameTimer, INFINITE);
			return;
		}
	}
	const long long end = (busy ? sampled : Com_Qpc()) + ticks;
	while (Com_Qpc() < end)
		;
}

#ifdef T6_STORE_SP
bool Campaign_CanDrawSubframe();
#else
extern const dvar_t *com_dedicated;
#endif
static const dvar_t *com_submillisecondFrames;

// Only consider a second screen update if the QPC deadline is already due in this
// millisecond. Keep dedicated servers, Theater, migration, menus and loading on whole
// ticks. Campaign checks its own renderer and connection state.
static void Com_RegisterSubframes()
{
	if (!com_submillisecondFrames)
		com_submillisecondFrames = _Dvar_RegisterBool("com_submillisecondFrames", false, 0,
		    "Experimental: allow extra screen frames between game ticks (MP/ZM require fixed movement)");
}

bool Com_CanDrawSubframe()
{
	if (!com_submillisecondFrames || !Dvar_GetBool(com_submillisecondFrames))
		return false;
#ifdef T6_STORE_SP
	return Campaign_CanDrawSubframe();
#else
	return !Dvar_GetInt(com_dedicated) &&
	       CL_GetLocalClientConnectionState(LOCAL_CLIENT_0) == CA_ACTIVE &&
	       CL_GetLocalClientMigrationState(LOCAL_CLIENT_0) == CMSTATE_INACTIVE &&
	       !Demo_IsPlaying() && CL_FixedMovement();
#endif
}

// src: Com_FrameWait. Enhanced: the cadence and the precise wait (see the top of this file). Returns the frame's msec
// on the game's millisecond clock and sets com_frameTime. Zero is reserved for an extra screen update.
int Com_FrameWaitPrecise(int maxFps)
{
	if (!s_qpcFrequency)
	{
		LARGE_INTEGER frequency;
		QueryPerformanceFrequency(&frequency);
		s_qpcFrequency = frequency.QuadPart;
		s_frameTimer = CreateWaitableTimerExW(0, 0, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
	}
	long long period = maxFps > 0 ? s_qpcFrequency / maxFps : 0;
	long long millisecond = s_qpcFrequency / 1000;
	// With no cap there is no timer sleep to replace.
	const bool busy = period && com_busyWait && Dvar_GetBool(com_busyWait);
	// Switching to uncapped must not serve out the previous cap's outstanding deadline.
	if (!period)
		s_nextFrame = 0;
	bool canTrySubframe = maxFps == 0 || maxFps > 1000;
	for (;;)
	{
		Com_EventLoop();
		int now = Sys_Milliseconds();
		const unsigned elapsed = (unsigned)now - (unsigned)com_frameTime;
		if (elapsed > 0x7fffffffu)
			com_frameTime = now;  // clock reset, not a forward wrap
		int msec = elapsed <= 0x7fffffffu ? (int)elapsed : 0;
		long long qpc = Com_Qpc();
		bool ready = msec >= 1;
		if (canTrySubframe && !elapsed && qpc >= s_nextFrame)
		{
			ready = Com_CanDrawSubframe();
			canTrySubframe = false;  // no repeated checks while waiting for this tick
		}
		if (ready && qpc >= s_nextFrame)
		{
			// the next frame one period after this one was due, unless this one is more than a period late
			s_nextFrame = period && qpc - s_nextFrame < period ? s_nextFrame + period : qpc + period;
			com_frameTime = now;
			return msec;
		}
		long long wait = s_nextFrame - qpc;
		// Once the deadline has passed, check the clock at most 50 us apart. Avoid a
		// blind quarter-millisecond spin across the deadline on fast frames.
		if (wait <= 0)
			wait = millisecond / 20;
		if (wait > millisecond)
			wait = millisecond;  // the event loop at least once a millisecond
		Com_SleepTicks(qpc, wait, busy);
	}
}

void Com_WaitForClient()
{
	if (!R_RenderOverlap())  // P0009
	{
		long long start = FrameTiming_Now();
		Sys_WaitRenderer();
		FrameTiming_Add(FRAME_TIMING_WAIT_RENDERER, start);
	}
	long long start = FrameTiming_Now();
	R_WaitForFrameLatency();  // P0007
#ifdef T6_EXPLICIT
	R_VkFrameStart();  // P0166: the low latency modes' wait (the Vulkan renderer's, in place of P0007's)
#endif
	FrameTiming_Add(FRAME_TIMING_WAIT_DISPLAY, start);
}

#ifndef T6_STORE_SP  // the campaign's frame: enhanced/campaign/common_sp.cpp
#ifdef T6_STORE_ZM
void Content_UpdateUnreleasedPack();  // P0150, enhanced/qcommon/content_store.cpp
#endif

#include "universal/win_common.h"
#include "win32/win_gamepad.h"
#include "win32/win_local.h"

// B0904: same client work as src Com_FrameClient, without its trailing Sleep loop.
// The value assigned by Com_FrameAfterWait is a duration, not a clock deadline.
// A negative Sys_Milliseconds() could leave that loop asleep for almost 25 days.
void sub_140473AB0();
void VCS_Frame();
void sub_1401AE430(LocalClientNum_t localClientNum, int msec);
int sub_140430860();
void sub_1404071C0(LocalClientNum_t localClientNum, int value);
void sub_1400C7720(int msec);
void sub_140498A50(ControllerIndex_t controllerIndex);
void sub_1403B6FA0(int arg, int msec, const char *name);
extern int store_140E61798;
extern bool store_140A5AAAB;
extern bool store_1443C561D[][0xB0];  // a flag per controller, set once under CRITSECT_AUDIO_PHYSICS
extern bool store_1443C56DD;
extern unsigned long long store_143ED9A18[];
extern int store_142155E08;
extern int store_1444BA284;        // com_statmon: the previous frame's time
extern unsigned int store_142161684;
extern const dvar_t *com_statmon;
extern const dvar_t *cl_paused;
void Cbuf_Execute(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex);
void SCR_UpdateScreen();

static void Com_FrameClientEnhanced(int msec)
{
	Com_EventLoop();
	Cbuf_Execute(LOCAL_CLIENT_0, Com_LocalClient_GetControllerIndex(LOCAL_CLIENT_0));
	sub_140473AB0();
	VCS_Frame();
	sub_1401AE430(LOCAL_CLIENT_0, msec);
	store_142161684 &= ~2u;
	LocalClientNum_t primary = Com_LocalClients_GetPrimary();
	if (!(store_140E61798 & ~2))
	{
		int value = sub_140430860();
		if (value < 0)
			value = 1;
		if (Sys_TryEnterCriticalSection(CRITSECT_AUDIO_PHYSICS))
		{
			ControllerIndex_t controller = Com_LocalClient_GetControllerIndex(primary);
			bool *done = store_140A5AAAB ? &store_1443C56DD : &store_1443C561D[controller][0];
			if (!*done)
			{
				sub_1404071C0(primary, value);
				if (value == 16)
					store_143ED9A18[controller] |= 2;
				*done = true;
			}
			Sys_LeaveCriticalSection(CRITSECT_AUDIO_PHYSICS);
		}
	}
	sub_1400C7720(msec);
	SCR_UpdateScreen();
	int paused = Dvar_GetInt(cl_paused);
	ControllerIndex_t controller0 = Com_LocalClient_GetControllerIndex(LOCAL_CLIENT_0);
	if (controller0 != INVALID_CONTROLLER_PORT)
	{
		if (store_140E61798 == 10 && !paused)
			sub_140498A50(controller0);
		else
			GPad_StopRumbles(controller0);
	}
	if (Dvar_GetBool(com_statmon))
	{
		if (store_142155E08)
		{
			sub_1403B6FA0(1, 3000, "code_warning_file");
			store_142155E08 = 0;
		}
		int previous = store_1444BA284;
		store_1444BA284 = Sys_Milliseconds();
		if ((int)((unsigned)store_1444BA284 - (unsigned)previous) > 33 && previous)
			sub_1403B6FA0(0, 3000, "code_warning_fps");
	}
}

// Keep the late input pump and the normal screen path (including late latch). Never
// pass zero to Com_FrameAfterWait: it would turn the zero into a simulation millisecond.
// P0095 retains presses between full steps and replaces the partial prediction.
static void Com_DrawSubframe()
{
	Com_WaitForClient();
	Com_EventLoop();
	if (!Com_CanDrawSubframe())
		return;  // the event pump may have disconnected or started a migration
	const int frame = cls.frametime, real = cls.realFrametime;
	const float base = cls.frametime_base;
	cls.frametime = cls.realFrametime = 0;
	cls.frametime_base = 0.0f;
	SCR_UpdateScreen();
	cls.frametime = frame;
	cls.realFrametime = real;
	cls.frametime_base = base;
}

// src: Store 1403A4010 Com_Frame_Try_Block_Function. Enhanced: the wait (Com_FrameWaitPrecise), and before the client
// reads its input the wait for the render thread (P0009) and the frame-latency wait (P0007); the stage timing.
void Com_Frame_Try_Block_Function()
{
	CustomGames_UpdateStartup();
#ifdef T6_STORE_ZM
	Content_UpdateUnreleasedPack();
#endif
	LocalClientNum_t localClientNum = Com_LocalClients_GetPrimary();
	sub_1403A2FF0(localClientNum);
	EnhancedConfig_WriteIfChanged();  // P0023: archived settings to t6_enhanced.cfg when one changed
	OfflinePlayerName_Update();       // P0025: the offline player's name follows the `name` setting
	store_14226A120 = 0;
	int minMsec = 1;
	int maxFps = Com_FrameMaxFps();
	if (maxFps > 0)
	{
		minMsec = 1000u / (unsigned int)maxFps;
		if (!minMsec)
			minMsec = 1;
	}
	int msec = Com_FrameWaitPrecise(maxFps);
	long long frameStart = FrameTiming_Now();
	if (!msec)
	{
		Com_DrawSubframe();
		FrameTiming_Add(FRAME_TIMING_MAIN_FRAME, frameStart);
		FrameTiming_EndFrame();
		Renderer_FrameDone();
		return;
	}
	int index = (int)((unsigned)com_lastFrameIndex % 3u);
	// B0904: restart at the same phase before signed overflow (2147483646 % 3 == 0).
	com_lastFrameIndex = (unsigned)com_lastFrameIndex >= 2147483645u ? (index + 1) % 3 : com_lastFrameIndex + 1;
	int clientMsec;
	if (Com_FrameAfterWait(localClientNum, minMsec, index, msec, &clientMsec))
	{
		Com_WaitForClient();
		Com_FrameClientEnhanced(clientMsec);
	}
	FrameTiming_Add(FRAME_TIMING_MAIN_FRAME, frameStart);
	FrameTiming_EndFrame();
	Renderer_FrameDone();  // P0191
}
#endif
#include "database/db_registry.h"
#include "enhanced/local_demonware.h"
#include "enhanced/online_service.h"
#include "universal/q_shared.h"

extern const char *store_14420E670;
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);  // 14046CA30

// src: Store MP 1403A0290, ZM 1403A0590 Com_ExecStartupConfigs. Enhanced (P0023): t6_enhanced.cfg's text is added after the bindings,
// before the buffer runs, so its settings are in place before the hardware profile is applied (Com_Init applies it
// next) and before anything reads them.
void SV_SnapshotRate_Register();  // enhanced/server_mp/sv_main_mp.cpp

void Com_ExecStartupConfigs(LocalClientNum_t localClientNum, const char *configFile)
{
	char controls[64];
#ifdef T6_STORE_SP  // 140368190
	Cbuf_AddText(localClientNum, "exec default.cfg\n");
	Com_sprintf(controls, sizeof(controls), "default_controls_%s.cfg", store_14420E670);
	if (DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, controls, true, -1).data)
		Cbuf_AddText(localClientNum, va("exec %s\n", controls));
	else
		Cbuf_AddText(localClientNum, "exec default_controls.cfg\n");
#else
	Cbuf_AddText(localClientNum, "exec default_mp.cfg\n");
	Com_sprintf(controls, sizeof(controls), "default_mp_controls_%s.cfg",
	            Com_IsDedicatedServer() ? "english" : store_14420E670);
	if (DB_FindXAssetHeader(ASSET_TYPE_RAWFILE, controls, true, -1).data)
		Cbuf_AddText(localClientNum, va("exec %s\n", controls));
	else
		Cbuf_AddText(localClientNum, "exec default_mp_controls.cfg\n");
#endif
	if (configFile)
		Cbuf_AddText(localClientNum, va("exec %s\n", configFile));
#ifdef T6_STORE_ZM
	Cbuf_AddText(localClientNum, va("binds %s\n", "bindings_zm.bdg"));
#elif defined(T6_STORE_SP)
	Cbuf_AddText(localClientNum, va("binds %s\n", "bindings_sp.bdg"));
#else
	Cbuf_AddText(localClientNum, va("binds %s\n", "bindings_mp.bdg"));
#endif
	Cbuf_AddText(localClientNum, va("updateMustHaveBindings\n"));
	Renderer_RegisterChoice();  // P0191, before the mode-specific settings file is executed
	if (!com_busyWait)
		com_busyWait = _Dvar_RegisterBool("com_busyWait", false, 0,
		    "Spin instead of sleeping at the CPU frame cap (higher CPU use, for timing comparisons)");
	Com_RegisterSubframes();
#ifndef T6_STORE_SP  // no names, snapshots, Theater or unlocks in the campaign
	OfflinePlayerName_Register();  // P0025, so the file can set it
	SV_SnapshotRate_Register();  // P0060, likewise
	OnlineService_Register();  // P0167, likewise
	_Dvar_RegisterString("t6_videosFolder", LocalDemonware_VideosFolder(), 0);  // P0139, for Theater's message
#ifndef T6_STORE_ZM
	UnlockAll_Register();  // P0134, the unlockall command
#endif
#endif
	EnhancedConfig_AddToBuffer(localClientNum);
	Cbuf_Execute(localClientNum, Com_LocalClient_GetControllerIndex(localClientNum));
	Cbuf_Execute(localClientNum, Com_LocalClient_GetControllerIndex(localClientNum));
#ifndef T6_STORE_SP
	OfflinePlayerName_UpdateAtStartup();
#endif
}

#endif
