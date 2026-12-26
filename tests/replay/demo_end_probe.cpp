// Recording and playback exit. Compare all footer bytes, message output, worker/event order, dvar arguments
// and the state observed inside the shutdown callbacks.
#include "demo/demo_stream_store.h"
#include "server/server.h"
#include "universal/dvar.h"
#include <cstdint>
#include <cstring>

#define MS __attribute__((ms_abi))
demoMain demo;
serverStatic_t svs;
demoFileBuffer_t s_demoFileBuffer;
downloadStreamingInformation_t s_contentServerDownloadFileStream;
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
LocalClientNum_t primaryLocalClient;
int num_heli_height_lock_patches;
float com_codeTimeScale;
bool store_14421181E;
extern "C"
{
	void *store_webmStreamingEvent, *store_demoEvent1, *store_demoEvent2;
	bool store_demoEventPending, store_demoStreaming, store_demoRendering;
	unsigned long long store_demoFlags;
	char store_demoSavedAuthMode[64];
	unsigned char *store_demoWorker;
}
const dvar_t *ui_lobbypopup, *demo_client, *demo_pause, *demo_freeCameraLockOnOrbitRadius;
const dvar_t *demo_highlightReelPlayerFilter, *demo_highlightReelTransitionFilter;
const dvar_t *demo_highlightReelStylesFilter, *demo_highlightReelNumberOfSegments;
const dvar_t *demo_highlightReelMinimumStarsFilter, *demo_highlightReelGameResultFilter;
const dvar_t *webm_httpAuthMode;

static dvar_t vars[11];
static demoPlayback playback;
static unsigned char worker[64];
static demoMain *state;
static int *out, attempts, seed;
static void logCall(int id, int a = 0, int b = 0, int c = 0)
{
	*out++ = id;
	*out++ = a;
	*out++ = b;
	*out++ = c;
	*out++ = state->state + state->shutdownInProgress * 4 + state->playbackInited * 8;
}

void Demo_Save(unsigned char *p, int n, bool a, bool b)
{
	logCall(1, p == state->msgBuf0 ? 0 : p == state->msgBuf1 ? 1 : -1, n, a + 2 * b);
}
extern "C" MS void Save(unsigned char *p, int n, bool a, bool b) { Demo_Save(p, n, a, b); }
extern "C" void Store_DemoWait(void *p, unsigned long long n) { logCall(2, p == worker + 24, n); }
extern "C" MS void Wait(void *p, unsigned long long n) { Store_DemoWait(p, n); }
extern "C" int SetEvent(void *event) { logCall(3, uintptr_t(event)); return 1; }
extern "C" MS int Event(void *event) { return SetEvent(event); }
extern "C" long long _time64(long long *p) { logCall(4, p == nullptr); return 0x123456789LL; }
extern "C" MS long long Now(long long *p) { return _time64(p); }
struct qtime_s;
void Com_RealTimeFromTime(int t, qtime_s *, bool local) { logCall(5, t, local); }
extern "C" MS void Real(int t, qtime_s *p, bool local) { Com_RealTimeFromTime(t, p, local); }
void Demo_AbortFileShareDownload(ControllerIndex_t c) { logCall(6, c); }
extern "C" MS void Abort(ControllerIndex_t c) { Demo_AbortFileShareDownload(c); }
extern "C" bool Store_DemoStopWebM() { logCall(7); return attempts-- <= 0; }
extern "C" MS bool Stop() { return Store_DemoStopWebM(); }
extern "C" void Sleep(unsigned int ms) { logCall(8, ms); }
extern "C" MS void Delay(unsigned int ms) { Sleep(ms); }
static int text(const char *s)
{
	if (!strcmp(s, "none")) return 1;
	if (!strcmp(s, "saved mode")) return 2;
	if (!strcmp(s, "0")) return 3;
	return -1;
}
int Dvar_StringToEnum(const DvarLimits *, const char *s) { logCall(9, text(s)); return 5; }
extern "C" MS int Enum(const DvarLimits *d, const char *s) { return Dvar_StringToEnum(d, s); }
void Dvar_SetVariant(dvar_t *d, DvarValue v, DvarSetSource source)
{
	int value = d->type == DVAR_TYPE_STRING ? text(v.string) : d->type == DVAR_TYPE_BOOL ? int(v.enabled) : v.integer;
	logCall(10, d - vars, value, source);
}
extern "C" MS void Variant(dvar_t *d, DvarValue *v, DvarSetSource s) { Dvar_SetVariant(d, *v, s); }
void Dvar_SetIntFromSource(const dvar_t *d, int n, DvarSetSource s) { logCall(11, d - vars, n, s); }
extern "C" MS void Integer(const dvar_t *d, int n, DvarSetSource s) { Dvar_SetIntFromSource(d, n, s); }
void Dvar_SetFloatFromSource(const dvar_t *d, float n, DvarSetSource s) { logCall(12, d - vars, int(n), s); }
extern "C" MS void Radius(const dvar_t *d, float n, DvarSetSource s) { Dvar_SetFloatFromSource(d, n, s); }
void Com_Shutdown(const char *s) { logCall(13, strcmp(s, "EXE_DEMOFINISHED"), playback.clipState); }
extern "C" MS void Shutdown(const char *s) { Com_Shutdown(s); }
bool Com_IsDedicatedServer() { logCall(14); return seed & 1; }
extern "C" MS bool Dedicated() { return Com_IsDedicatedServer(); }
extern "C" void Store_DemoAfterShutdown1() { logCall(15); }
extern "C" void Store_DemoAfterShutdown2() { logCall(16); }
extern "C" MS void Post1() { Store_DemoAfterShutdown1(); }
extern "C" MS void Post2() { Store_DemoAfterShutdown2(); }

extern "C" void EndRun(uintptr_t *addresses, int test, int *result)
{
	seed = test;
	out = result;
	attempts = seed % 3;
	const bool original = addresses != nullptr;
	uintptr_t fn = original ? *addresses++ : 0;
#define GLOBAL(name) auto &name = original ? *reinterpret_cast<decltype(::name) *>(*addresses++) : ::name
	GLOBAL(demo);
	state = &demo;
	GLOBAL(svs);
	GLOBAL(s_demoFileBuffer);
	GLOBAL(s_contentServerDownloadFileStream);
	GLOBAL(primaryLocalClient);
	GLOBAL(clientGameStates);
	GLOBAL(num_heli_height_lock_patches);
	GLOBAL(com_codeTimeScale);
	GLOBAL(store_14421181E);
	GLOBAL(store_webmStreamingEvent);
	GLOBAL(store_demoEvent1);
	GLOBAL(store_demoEvent2);
	GLOBAL(store_demoEventPending);
	GLOBAL(store_demoStreaming);
	GLOBAL(store_demoRendering);
	GLOBAL(store_demoFlags);
	GLOBAL(store_demoSavedAuthMode);
	GLOBAL(store_demoWorker);
	const dvar_t **slots[] = {&ui_lobbypopup, &demo_client, &demo_pause, &demo_freeCameraLockOnOrbitRadius,
	    &demo_highlightReelPlayerFilter, &demo_highlightReelTransitionFilter, &demo_highlightReelStylesFilter,
	    &demo_highlightReelNumberOfSegments, &demo_highlightReelMinimumStarsFilter, &demo_highlightReelGameResultFilter,
	    &webm_httpAuthMode};
	for (int i = 0; i < 11; ++i)
	{
		vars[i].name = seed % 17 ? "test" : nullptr;
		vars[i].type = i == 2 ? (seed & 2 ? DVAR_TYPE_BOOL : DVAR_TYPE_STRING)
		                      : (seed & 4 ? DVAR_TYPE_STRING : DVAR_TYPE_ENUM);
		auto slot = original ? reinterpret_cast<const dvar_t **>(*addresses++) : slots[i];
		*slot = seed % 13 || (i != 0 && i != 2 && i != 10) ? &vars[i] : nullptr;
	}
	strcpy(store_demoSavedAuthMode, "saved mode");
	store_demoWorker = worker;
	store_demoEvent1 = (void *)1;
	store_demoEvent2 = (void *)2;
	store_webmStreamingEvent = (void *)3;
	store_demoEventPending = seed & 8;
	store_demoStreaming = store_demoRendering = store_14421181E = true;
	store_demoFlags = ~0ULL;
	num_heli_height_lock_patches = 28;
	com_codeTimeScale = 0.5f;
	primaryLocalClient = LOCAL_CLIENT_0;
	clientGameStates[0].localClientNum = seed & 16 ? LOCAL_CLIENT_0 : (LocalClientNum_t)1;
	clientGameStates[0].controllerIndex = (ControllerIndex_t)3;
	svs.time = 34917;
	s_demoFileBuffer.readPos = 12345;
	auto &stream = s_contentServerDownloadFileStream;
	stream.currentPhase = seed % 7;
	stream.fileInfo.fileSize = seed & 32 ? 65536 : 131072;
	static const int positions[] = {0, 65535, 65536, 65537};
	stream.streamBuffer.writer = positions[(seed >> 1) % 4];
	demo.state = (demoState)((seed / 7) % 3);
	demo.playbackInited = seed & 64;
	demo.playback = demo.playbackInited ? &playback : nullptr;
	demo.playbackMode = (seed >> 2) & 3;
	demo.endFlag = !(seed & 128);
	demo.shutdownInProgress = false;
	playback.clipState = 3;
	demo.header.version = 42;
	demo.msgBufFlag = seed & 1;
	demo.msg = {};
	demo.msg.data = demo.msgBufFlag ? demo.msgBuf1 : demo.msgBuf0;
	demo.msg.bit = seed % 8;
	demo.msg.cursize = 1;
	demo.msg.maxsize = seed % 5 + 2;
	memset(demo.msg.data, 0x84, 8);
	memset(&demo.footer, 0, sizeof(demo.footer));
	demo.footer.numConnectedPlayers = seed % 19;
	for (int i = 0; i < 18; ++i)
	{
		auto &p = demo.footer.connectedPlayers[i];
		p.clientNum = (ClientNum_t)(17 - i);
		p.disconnectTime = i % 3 ? 0 : 17;
		p.assignedTeam = 2;
		p.assignedFFATeam = 4;
		demo.snapshot.client[i].team = i & 1 ? 9 : 1;
		demo.snapshot.client[i].ffaTeam = 8 + i;
	}
	if (original)
		reinterpret_cast<void (MS *)(bool)>(fn)(seed & 128);
	else
		Demo_End(seed & 128);
	logCall(17, demo.msg.cursize, demo.msg.bit, demo.msg.overflowed);
	logCall(18, store_demoEventPending, store_demoStreaming, store_demoRendering);
	logCall(19, demo.endFlag, playback.clipState, store_14421181E);
	logCall(20, num_heli_height_lock_patches, com_codeTimeScale * 2, s_demoFileBuffer.readPos);
	memcpy(result + 256, &store_demoFlags, 8);
	memcpy(result + 258, demo.msg.data, 8);
	memcpy(result + 260, &demo.footer, sizeof(demo.footer));
}
