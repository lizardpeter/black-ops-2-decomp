// Each call records its arguments in order, followed by the mutable frame state. Only the original uses MS ABI.
#include "demo/demo_stream_store.h"
#include "client_mp/party.h"
#include "universal/dvar.h"
#include <cstring>
#include <cstdint>
#include <cstdlib>

#define MS __attribute__((ms_abi))
demoMain demo;
demoFileBuffer_t s_demoFileBuffer;
demoFileShareTaskHandler s_demoFileShareTaskHandle;
downloadStreamingInformation_t s_contentServerDownloadFileStream;
float com_codeTimeScale;
PartyData_s g_lobbyData;
LocalClientNum_t primaryLocalClient;
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
const dvar_t *demo_pause, *demo_downloadStreamRetryWaitTime;

static int *out, seed;
static void record(int id, int a = 0, int b = 0, int c = 0, int d = 0)
{
	*out++ = id;
	*out++ = a;
	*out++ = b;
	*out++ = c;
	*out++ = d;
}

int Sys_Milliseconds() { record(1); return 20000; }
extern "C" MS int Clock() { return Sys_Milliseconds() + 100; }
extern "C" MS int Parse(const char *s) { return atoi(s); }

#define OBSERVE(name, args, pass, body) \
	void name args { body; } \
	extern "C" MS void Hook##name args { name pass; }

using L = LocalClientNum_t;
using C = ControllerIndex_t;
OBSERVE(Demo_ActivateInformationScreen, (L l, demoInformationScreenTypes t, int ms, const char *s), (l, t, ms, s),
        record(2, l, t, ms, strcmp(s, "fade_out")))
OBSERVE(Demo_SetDefaultClient, (L l, ClientNum_t n), (l, n), record(3, l, n))
OBSERVE(Demo_HandleHoldInput, (L l, int key, bool held), (l, key, held), record(4, l, key, held))
OBSERVE(Demo_OpenDollyCamMarkerPopUp, (L l), (l), record(5, l))
OBSERVE(Demo_UpdateLockOnCameraHighlight, (L l), (l), record(6, l))
OBSERVE(Demo_HighlightReelUpdate, (L l), (l), record(7, l))
OBSERVE(Cbuf_AddText, (L l, const char *text), (l, text), record(8, l, strcmp(text, "demo_jumptostart\n")))
OBSERVE(LiveFileshare_DownloadSummary, (C c), (c), record(9, c))
OBSERVE(LiveFileshare_UpdateSlots, (C c, bool force), (c, force), record(10, c, force))
OBSERVE(Demo_DownloadFile, (C c, char *, unsigned long long id, int size, bool user, const char *mode),
        (c, nullptr, id, size, user, mode), record(11, c, id, size, user); record(12, id >> 32, mode != nullptr))
OBSERVE(Demo_DownloadNextFileSegment, (), (), record(13))

int Demo_GetKeyFrameForJumpBack(L l, int t) { record(14, l, t); return seed & 4 ? 17 : -1; }
extern "C" MS int Jump(L l, int t) { return Demo_GetKeyFrameForJumpBack(l, t); }
bool LiveFileShare_IsReady(C c, bool check) { record(15, c, check); return !(seed & 8); }
extern "C" MS bool Ready(C c, bool check) { return LiveFileShare_IsReady(c, check); }

static demoPlayback playback;
static dvar_t pauseVar, waitVar;

extern "C" void FrameRun(uintptr_t *addresses, int test, int *result)
{
	seed = test;
	out = result;
	const bool original = addresses != nullptr;
#define GLOBAL(type, name) type &name = original ? *reinterpret_cast<type *>(*addresses++) : ::name
	uintptr_t fn = original ? *addresses++ : 0;
	GLOBAL(demoMain, demo);
	GLOBAL(demoFileBuffer_t, s_demoFileBuffer);
	GLOBAL(demoFileShareTaskHandler, s_demoFileShareTaskHandle);
	GLOBAL(downloadStreamingInformation_t, s_contentServerDownloadFileStream);
	GLOBAL(float, com_codeTimeScale);
	GLOBAL(PartyData_s, g_lobbyData);
	GLOBAL(LocalClientNum_t, primaryLocalClient);
	ClientGameState &cg = original ? *reinterpret_cast<ClientGameState *>(*addresses++) : clientGameStates[0];
	GLOBAL(const dvar_t *, demo_pause);
	GLOBAL(const dvar_t *, demo_downloadStreamRetryWaitTime);

	unsigned int random = test + 731;
	auto next = [&](unsigned int n) {
		random = random * 1664525 + 1013904223;
		return (random >> 8) % n;
	};
	com_codeTimeScale = 0.25f;
	primaryLocalClient = LOCAL_CLIENT_0;
	cg.localClientNum = next(3) ? LOCAL_CLIENT_0 : INVALID_LOCAL_CLIENT;
	cg.controllerIndex = CONTROLLER_INDEX_0;
	pauseVar.type = DVAR_TYPE_BOOL;
	pauseVar.current.enabled = next(2);
	if (next(3) == 0)
	{
		pauseVar.type = DVAR_TYPE_STRING;
		pauseVar.current.string = next(2) ? "1" : "0";
	}
	demo_pause = next(4) ? &pauseVar : nullptr;
	waitVar.type = DVAR_TYPE_INT;
	waitVar.current.integer = 250;
	demo_downloadStreamRetryWaitTime = next(4) ? &waitVar : nullptr;

	demo.state = next(4) ? DEMO_STATE_PLAYING : (demoState)next(2);
	demo.playbackInited = next(6) != 0;
	demo.playback = demo.playbackInited ? &playback : nullptr;
	demo.playbackMode = next(4);
	demo.header.isDemoClip = next(2);
	demo.shutdownInProgress = next(5) == 0;
	demo.jumpToStart = next(2);
	demo.jumpToStartIssued = next(2);
	demo.shortIntro = next(2);
	playback.overridePause = next(2);
	playback.completed = next(2);
	playback.clipState = next(6);
	playback.clipTime = test & 1 ? 0x7ffffffc : 123;
	playback.informationScreenActive = next(4) != 0;
	playback.informationScreenType = (demoInformationScreenTypes)next(5);
	static const int times[] = {1999, 2000, 4999, 5000, 5999, 6000, 14999, 15000};
	playback.informationScreenActivateTime = 20000 - times[next(8)];
	playback.waitingForDownloadData = next(2);
	playback.holdCmd = {bool(next(2)), 87, 20000 - 249 - int(next(2))};
	playback.cancelRepositioning = next(2);

	g_lobbyData.retryDemoDownload = next(2);
	g_lobbyData.demoFileId = next(3) ? 0x12345678aabbccddULL : 0;
	g_lobbyData.demoFileSize = 524288;
	g_lobbyData.demoIsUserFile = next(2);
	s_demoFileShareTaskHandle = {true, CONTROLLER_INDEX_0, 987};
	s_demoFileBuffer = {next(4) ? demo.msgBuf0 : nullptr, 131072, 4096};
	auto &stream = s_contentServerDownloadFileStream;
	stream.controllerIndex = CONTROLLER_INDEX_0;
	stream.currentPhase = next(7);
	stream.streamBuffer.writer = next(4) ? 65536 + 4096 - next(2) : 0;
	stream.fileInfo.fileSize = next(4) ? 524288 : 65536;
	stream.active = next(2);
	stream.retryAttempts = next(3);
	stream.markedForRetry = next(2);
	stream.downloadFailedTime = 20000 - 250 * stream.retryAttempts + next(2);

	if (original)
		reinterpret_cast<void (MS *)(int, int)>(fn)(13, 37);
	else
		Demo_Frame(13, 37);
	record(20, playback.clipTime, playback.informationScreenActive, playback.cancelRepositioning, demo.jumpToStartIssued);
	record(21, stream.markedForRetry, playback.waitingForDownloadData, g_lobbyData.retryDemoDownload, com_codeTimeScale * 4);
	record(22, s_demoFileShareTaskHandle.isAbortingFileshareTask, s_demoFileShareTaskHandle.abortResetTime);
}
