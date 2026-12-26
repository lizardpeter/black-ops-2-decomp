// qcommon/common.cpp, enhanced, for the campaign: its frame (14036B5C0) with the precise frame cap (P0006) and, before
// the client reads its input, the waits that keep the queue short (P0007, P0009, P0166). enhanced/qcommon/common.cpp
// has the reasons and Com_FrameWaitPrecise.
//
// The campaign's frame is Store MP's (1403A4010, src/qcommon/common.cpp) without the demo and dedicated server parts
// and without the rumble at the end; the client's part before the second event loop is a function (1401A2C30); and
// after the client frame it opens the first menu once the intro has been shown.
#if defined(T6_STORE) && defined(T6_STORE_SP)
#define T6_SOURCE "qcommon/common.cpp"

#include "enhanced/dxgi_flip.h"
#include "enhanced/enhanced_config.h"
#include "enhanced/frame_timing.h"
#include "enhanced/renderer_choice.h"
#include "enhanced/gfx_vk/r_latency.h"

#include "client/client.h"
#include "qcommon/qcommon.h"
#include "qcommon/threads.h"
#include "universal/win_common.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"

#include <windows.h>

void *operator new(unsigned long long size);
void operator delete(void *p, unsigned long long size) noexcept;

extern const dvar_t *com_maxfps;
extern const dvar_t *com_statmon;
extern const dvar_t *sv_running;
T6_STATIC int com_lastFrameIndex T6_AT("", "com_lastFrameIndex");
T6_STATIC int com_lastFrameTime[3] T6_AT("", "com_lastFrameTime");
T6_STATIC float com_lastFrameTime_base[3] T6_AT("", "com_lastFrameTime_base");
void Cbuf_Execute(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex);
void TaskManager2_ProcessTasks(ControllerIndex_t controllerIndex);
int Com_TimeScaleMsec(int msec);
void SCR_UpdateScreen();
void Com_EventLoop();
int Com_FrameWaitPrecise(int maxFps);
bool Com_CanDrawSubframe();
void Com_WaitForClient();
extern int campaign_errorEntered;
extern int campaign_rendererStarted;
extern int campaign_updateNesting;

extern int store_14226A120;
extern int store_1427F1B58;
extern unsigned int store_142161684;
extern int store_140E61798;
extern bool store_140A5AAAB;
extern bool store_1443C561D[][0xB0];
extern bool store_1443C56DD;
extern unsigned long long store_143ED9A18[];
extern int store_142155E08;
extern int store_1444BA284;
struct StoreQueuedCall { bool pending; void (*func)(void *); void *arg; };
extern bool store_14413FEED;
extern int store_14413FEE8;
extern StoreQueuedCall store_1441AFEF0[];
struct StoreFrameTask { void *context; void *unknown8; void (*func)(); void *unknown18[4]; };
extern void *store_143ED0528;
extern bool store_143E039FF;
extern int store_143ED03D4;
extern void *store_141EF8518;
void sub_14034E880();
int sub_14082AEF0(void *queue, StoreFrameTask *task);
void sub_14034E990();
extern bool store_143ED0578;
extern void *store_143ED0570;
extern bool store_143E33FED;
void *dwGetTwitchService(int controller);
void *bdLobbyService_getMessaging(void *service);
void sub_1405B7C10(int controller, void *arg);
bool sub_1407893BC(void *context, int arg1, int arg2);
void sub_1403A2FF0(LocalClientNum_t localClientNum);
void sub_1403CE3A0();
int SV_Frame(ControllerIndex_t controllerIndex, int msec);
void sub_1401AE430(LocalClientNum_t localClientNum, int msec);
int sub_140430860();
void sub_1404071C0(LocalClientNum_t localClientNum, int value);
void sub_1400C7720(int msec);
void sub_1403B6FA0(int arg, int msec, const char *name);

// The campaign's own (names made up)
void campaign_ClientBeginFrame(LocalClientNum_t localClientNum, int msec, float frameSec);  // 1401A2C30
void campaign_AfterScreen();                                                               // 1401AA9D0
void campaign_OpenMenu(LocalClientNum_t localClientNum, void *info);                       // 1403AB610
void campaign_MenuOpened();                                                                // 14036C5B0
extern int campaign_menuState;           // 141C98A34: 1 while the first menu waits for the intro
extern const dvar_t *campaign_intro;     // 141C1BF60: empty once it has been shown
extern char campaign_menuInfo[];         // 141C948E0, store_uiRefresh_info

// Its string; an enum dvar's is the value's name, or "" with no names
static const char *campaign_introText()
{
	if (campaign_intro->type != DVAR_TYPE_ENUM)
		return campaign_intro->current.string;
	if (!campaign_intro->domain.enumeration.stringCount)
		return "";
	return campaign_intro->domain.enumeration.strings[campaign_intro->current.integer];
}

static int MaxFps()
{
	return Dvar_GetInt(com_maxfps);
}

// The average of the last three frames, as Store MP's
static int AverageFrame(int minMsec, int index, int msec, float *frameSec)
{
	const unsigned maxMsec = Dvar_GetBool(sv_running) ? 100 : 5000;
	if ((unsigned)msec > maxMsec)
		msec = maxMsec;
	float seconds = (float)msec * 0.001f;
	if ((unsigned)msec > 40)
	{
		for (int i = 0; i < 3; i++)
		{
			com_lastFrameTime[i] += 40;
			com_lastFrameTime_base[i] += 0.040000003f;
		}
		com_lastFrameTime[index] = 0;
		com_lastFrameTime_base[index] = 0.0f;
		*frameSec = seconds;
		return msec;
	}
	for (int i = 0; i < 3; i++)
	{
		com_lastFrameTime[i] += msec;
		com_lastFrameTime_base[i] += seconds;
	}
	int last = com_lastFrameTime[index];
	if (last < minMsec)
		last = minMsec;
	com_lastFrameTime[index] =
		(com_lastFrameTime[1] + com_lastFrameTime[0] + com_lastFrameTime[2] - 2 * last) * 2 / 6;
	msec = (index + last) / 3;
	if (!msec)
		msec = 1;
	const float minSec = (float)minMsec * 0.001f;
	float lastBase = com_lastFrameTime_base[index];
	if (!(lastBase - minSec >= 0.0f))
		lastBase = minSec;
	const float sum = com_lastFrameTime_base[1] + com_lastFrameTime_base[0] + com_lastFrameTime_base[2];
	com_lastFrameTime_base[index] = (sum + sum - lastBase * 4.0f) * 0.16666667f;
	*frameSec = lastBase * 0.33333334f;
	return msec;
}

static void RunQueuedCalls()
{
	const int start = Sys_Milliseconds();
	InterlockedIncrement(&g_dvarCritSect.readCount);  // Sys_LockRead(&g_dvarCritSect)
	while (g_dvarCritSect.writeCount)
		Sleep(0);
	for (int i = 0; i < store_14413FEE8; i++)
	{
		StoreQueuedCall *call = &store_1441AFEF0[i];
		if (call->pending)
		{
			call->func(call->arg);
			call->pending = false;
		}
		if ((unsigned)Sys_Milliseconds() - (unsigned)start >= 10u)
			break;
	}
	InterlockedDecrement(&g_dvarCritSect.readCount);
}

static void RunOnlineTasks()
{
	if (store_143ED0528 && !store_143E039FF && (int)((unsigned)Sys_Milliseconds() - (unsigned)store_143ED03D4) >= 30000)
	{
		store_143E039FF = true;
		StoreFrameTask *task = (StoreFrameTask *)operator new(sizeof(StoreFrameTask));
		*task = {store_141EF8518, 0, sub_14034E880, {}};
		if (sub_14082AEF0(store_143ED0528, task) < 0)
		{
			operator delete(task, sizeof(StoreFrameTask));
			sub_14034E990();
		}
	}
	if (store_143ED0578)
	{
		void *service = dwGetTwitchService(0);
		if (service && bdLobbyService_getMessaging(service) && store_143E33FED)
		{
			sub_1405B7C10(0, store_143ED0570);
			store_143ED0578 = false;
		}
	}
	while (sub_1407893BC(store_141EF8518, 1, 0))
		;
}

static void UpdateMenus(LocalClientNum_t primary)
{
	if (!(store_140E61798 & ~2))
	{
		int value = sub_140430860();
		if (value < 0)
			value = 2;
		if (Sys_TryEnterCriticalSection(CRITSECT_AUDIO_PHYSICS))
		{
			const ControllerIndex_t controller = Com_LocalClient_GetControllerIndex(primary);
			bool *done = store_140A5AAAB ? &store_1443C56DD : &store_1443C561D[controller][0];
			if (!*done)
			{
				sub_1404071C0(primary, value);
				if (value == 13)
					store_143ED9A18[controller] |= 2;
				*done = true;
			}
			Sys_LeaveCriticalSection(CRITSECT_AUDIO_PHYSICS);
		}
	}
	if (campaign_menuState == 1 && (!campaign_intro || !*campaign_introText()))
	{
		campaign_OpenMenu(primary, campaign_menuInfo);
		campaign_menuState = 0;
		campaign_MenuOpened();
	}
}

// Same campaign globals as SCR_UpdateScreen (cl_scrn_sp.cpp). Exclude
// remote loading updates, menu transitions and a renderer being restarted.
bool Campaign_CanDrawSubframe()
{
	return store_140E61798 == CA_ACTIVE && campaign_rendererStarted &&
	       !campaign_errorEntered && !campaign_updateNesting && Dvar_GetBool(sv_running);
}

// 14036B5C0
void Com_Frame_Try_Block_Function()
{
	const LocalClientNum_t localClientNum = Com_LocalClients_GetPrimary();
	sub_1403A2FF0(localClientNum);
	EnhancedConfig_WriteIfChanged();  // P0023
	store_14226A120 = 0;
	const int maxFps = MaxFps();
	int minMsec = maxFps > 0 ? 1000 / maxFps : 1;
	if (!minMsec)
		minMsec = 1;
	int msec = Com_FrameWaitPrecise(maxFps);
	const long long frameStart = FrameTiming_Now();
	if (!msec)
	{
		// P0006: an extra screen has no time to average or pass to the server.
		// The campaign owns its cls layout. Let its normal client entry sample
		// input after the queue waits and publish a zero-length client frame.
		Com_WaitForClient();
		campaign_ClientBeginFrame(localClientNum, 0, 0.0f);
		Com_EventLoop();
		if (Com_CanDrawSubframe())
		{
			SCR_UpdateScreen();
			campaign_AfterScreen();
		}
		FrameTiming_Add(FRAME_TIMING_MAIN_FRAME, frameStart);
		FrameTiming_EndFrame();
		Renderer_FrameDone();
		return;
	}
	const int index = (int)((unsigned)com_lastFrameIndex % 3u);
	// B0904: restart at the same phase before signed overflow (2147483646 % 3 == 0).
	com_lastFrameIndex = (unsigned)com_lastFrameIndex >= 2147483645u ? (index + 1) % 3 : com_lastFrameIndex + 1;
	float frameSec;
	msec = AverageFrame(minMsec, index, msec, &frameSec);
	TaskManager2_ProcessTasks(CONTROLLER_INDEX_0);
	if (store_14413FEED)
		RunQueuedCalls();
	Cbuf_Execute(localClientNum, Com_LocalClient_GetControllerIndex(localClientNum));
	RunOnlineTasks();
	const int scaledMsec = Com_TimeScaleMsec(msec);
	sub_1403CE3A0();
	msec = SV_Frame((ControllerIndex_t)0, scaledMsec);
	store_1427F1B58 = com_lastFrameTime[index];

	Com_WaitForClient();
	campaign_ClientBeginFrame(localClientNum, msec, frameSec);
	Com_EventLoop();
	Cbuf_Execute(LOCAL_CLIENT_0, Com_LocalClient_GetControllerIndex(LOCAL_CLIENT_0));
	sub_1401AE430(LOCAL_CLIENT_0, msec);
	store_142161684 &= ~2u;
	UpdateMenus(Com_LocalClients_GetPrimary());
	sub_1400C7720(msec);
	SCR_UpdateScreen();
	campaign_AfterScreen();
	if (Dvar_GetBool(com_statmon))
	{
		if (store_142155E08)
		{
			sub_1403B6FA0(1, 3000, "code_warning_file");
			store_142155E08 = 0;
		}
		const int previous = store_1444BA284;
		store_1444BA284 = Sys_Milliseconds();
		if ((unsigned)store_1444BA284 - (unsigned)previous > 33u && previous)
			sub_1403B6FA0(0, 3000, "code_warning_fps");
	}
	// B0904: store_1427F1B58 holds a duration. P0006 already paced this frame.
	FrameTiming_Add(FRAME_TIMING_MAIN_FRAME, frameStart);
	FrameTiming_EndFrame();
	Renderer_FrameDone();  // Retire the startup marker after 30 frames, as in MP and Zombies.
}

// R_VkFrameStart waits after the server frame here, where Store MP's enhanced frame waits just after IN_Frame: the
// campaign's IN_Frame is inside campaign_ClientBeginFrame, so its input is read after the wait too.
#endif
