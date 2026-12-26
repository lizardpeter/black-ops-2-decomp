// demo/demo_common.cpp:2612 (server 00909830). Store MP 1405DA4C0, Zombies 1405D9B30.
#ifdef T6_STORE
#include "demo/demo_stream_store.h"
#include "demo/demo_bits.h"
#include "client/cl_parse.h"
#include "server/server.h"
#include "ui/ui_register_dvars.h"
#include "universal/dvar.h"
#include <windows.h>

struct qtime_s
{
	int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
};
extern "C" long long _time64(long long *timer);
void Com_RealTimeFromTime(int time, qtime_s *qtime, bool local);
void Demo_Save(unsigned char *data, int size, bool final, bool flag);
void Demo_AbortFileShareDownload(ControllerIndex_t controller);
int Dvar_StringToEnum(const DvarLimits *domain, const char *value);
void Com_Shutdown(const char *reason);
extern bool store_14421181E;
extern const dvar_t *demo_client, *demo_pause, *demo_freeCameraLockOnOrbitRadius;
extern const dvar_t *demo_highlightReelPlayerFilter, *demo_highlightReelTransitionFilter;
extern const dvar_t *demo_highlightReelStylesFilter, *demo_highlightReelNumberOfSegments;
extern const dvar_t *demo_highlightReelMinimumStarsFilter, *demo_highlightReelGameResultFilter;
extern const dvar_t *webm_httpAuthMode;

// Store-only references. Names made up where there is no corresponding server symbol.
extern "C"
{
	extern HANDLE store_webmStreamingEvent;
	extern HANDLE store_demoEvent1, store_demoEvent2;
	extern bool store_demoEventPending, store_demoStreaming, store_demoRendering;
	extern unsigned long long store_demoFlags;
	extern char store_demoSavedAuthMode[];
	extern unsigned char *store_demoWorker;
	void Store_DemoWait(void *worker, unsigned long long value);
	bool Store_DemoStopWebM();
	void Store_DemoAfterShutdown1();
	void Store_DemoAfterShutdown2();
}

static_assert(__builtin_offsetof(clientState_s, team) == 4, "clientState_s.team");
static_assert(__builtin_offsetof(clientState_s, ffaTeam) == 8, "clientState_s.ffaTeam");
static_assert(__builtin_offsetof(demoMain, snapshot.client[0].team) == 0x9A51C, "demo.snapshot.client.team");
static_assert(__builtin_offsetof(demoMain, footer.connectedPlayers[0].disconnectTime) == 0x2062C, "disconnectTime");

static void Demo_FinishRecording()
{
	MSG_WriteBitsInline(&demo.msg, 1, 2);
	demo.footer.version = demo.header.version;
	demo.footer.endTime = svs.time;
	for (int i = 0; i < demo.footer.numConnectedPlayers; ++i)
	{
		demoConnectedPlayers &player = demo.footer.connectedPlayers[i];
		if (!player.disconnectTime)
		{
			player.disconnectTime = demo.footer.endTime;
			const clientState_s &client = demo.snapshot.client[player.clientNum];
			if (client.team != TEAM_SPECTATOR && client.team != player.assignedTeam)
				player.assignedTeam = client.team;
			if (client.ffaTeam != player.assignedFFATeam)
				player.assignedFFATeam = client.ffaTeam;
		}
	}
	Demo_Save(demo.msgBufFlag ? demo.msgBuf1 : demo.msgBuf0, demo.msg.cursize, true, false);
	Store_DemoWait(store_demoWorker + 0x18, 0);  // worker layout not mapped
}

static void SetDemoString(const dvar_t *dvar, const char *text)
{
	if (!dvar || !dvar->name)
		return;
	char buffer[1024];
	DvarValue value;
	if (dvar->type == DVAR_TYPE_STRING)
	{
		for (int i = 0; i < 1024; ++i)
		{
			buffer[i] = text[i];
			if (!buffer[i])
				break;
		}
		buffer[1023] = 0;
		value.string = buffer;
	}
	else
		value.integer = Dvar_StringToEnum(&dvar->domain, text);
	Dvar_SetVariant(const_cast<dvar_t *>(dvar), value, DVAR_SOURCE_INTERNAL);
}

static void Demo_RestorePreDemoSettings()
{
	Dvar_SetIntFromSource(demo_client, 0, DVAR_SOURCE_INTERNAL);
	store_demoFlags &= ~0x780000ULL;
	Dvar_SetBoolFromSource(demo_pause, false, DVAR_SOURCE_INTERNAL);
	Dvar_SetFloatFromSource(demo_freeCameraLockOnOrbitRadius, -100.0f, DVAR_SOURCE_INTERNAL);
	Dvar_SetIntFromSource(demo_highlightReelPlayerFilter, 0, DVAR_SOURCE_INTERNAL);
	Dvar_SetIntFromSource(demo_highlightReelTransitionFilter, 0, DVAR_SOURCE_INTERNAL);
	Dvar_SetIntFromSource(demo_highlightReelStylesFilter, 0, DVAR_SOURCE_INTERNAL);
	Dvar_SetIntFromSource(demo_highlightReelNumberOfSegments, 20, DVAR_SOURCE_INTERNAL);
	Dvar_SetIntFromSource(demo_highlightReelMinimumStarsFilter, 1, DVAR_SOURCE_INTERNAL);
	Dvar_SetIntFromSource(demo_highlightReelGameResultFilter, 0, DVAR_SOURCE_INTERNAL);
	SetDemoString(webm_httpAuthMode, store_demoSavedAuthMode);
	com_codeTimeScale = 1.0f;
	num_heli_height_lock_patches = 0;
}

void Demo_End(bool endFlag)
{
	const demoState previous = demo.state;
	demo.shutdownInProgress = true;
	if (previous == DEMO_STATE_RECORDING)
		Demo_FinishRecording();

	if (store_demoEventPending)
	{
		store_demoEventPending = false;
		SetEvent(store_demoEvent1);
	}
	store_demoStreaming = false;
	SetEvent(store_demoEvent2);
	qtime_s now;
	Com_RealTimeFromTime((int)_time64(nullptr), &now, true);
	s_demoFileBuffer.readPos = 0;
	demo.state = DEMO_STATE_IDLE;
	if (previous == DEMO_STATE_PLAYING)
	{
		const unsigned int phase = s_contentServerDownloadFileStream.currentPhase;
		// COMISS / JAE skips the abort only for an ordered comparison (B0876).
		if (phase > DOWNLOAD_STREAMING_STATE_FULL_FILE && phase - DOWNLOAD_STREAMING_STATE_FINISHED > 1 &&
		    !(Demo_GetStreamedDownloadProgress() >= 100.0f))
			Demo_AbortFileShareDownload(Com_LocalClient_GetControllerIndex(primaryLocalClient));

		if (demo.playbackMode & 1)
		{
			// B0877: no timeout if the WebM stream never stops.
			while (!Store_DemoStopWebM())
			{
				SetEvent(store_webmStreamingEvent);
				Sleep(10);
			}
			store_demoRendering = false;
			demo.endFlag = endFlag;
		}
		store_14421181E = false;
		if (demo.playbackInited)
			demo.playback->clipState = DEMO_CLIP_IDLE;
		SetDemoString(ui_lobbypopup, "none");
		Demo_RestorePreDemoSettings();
		Com_Shutdown("EXE_DEMOFINISHED");
		if (!Com_IsDedicatedServer())
		{
			Store_DemoAfterShutdown1();
			Store_DemoAfterShutdown2();
		}
	}
	demo.shutdownInProgress = false;
	demo.playbackInited = false;
}
#endif
