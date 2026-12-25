// client/cl_main.cpp (Store builds): CL_UploadStatsForController, which saves the player's stats as the game leaves a
// match, whatever ended it (its one caller is CL_Disconnect). The server has no client half; the names are the Xbox 360
// client MAP's (823D21E0). Black Ops II's Elite event log, eventAccumulator, gets a line for the match around it, whose
// methods the Store inlines some of: startMatch 8287EC18, flushCheck 8287E498.
//
// T6_STATS_UPLOADED(controller): what the enhanced build does with the stats (enhanced/client/cl_upload_stats.cpp).
#if defined(T6_STORE) && !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
#include "live/live.h"
#include "live/live_stats_store.h"
#include "ddl/ddl_state.h"
#include "demo/demo.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

#ifndef T6_STATS_UPLOADED
#define T6_STATS_UPLOADED(controller)
#endif

struct jsonWriter
{
	void *unknown0;
	void *unknown8;
	char *cursor;
	char *end;
	int depth;
	int logDepth;  // when the log's object was opened

	void beginObject();
	// write (inlined): printed at the cursor; false, and nothing, when it doesn't fit or is empty
	bool write(const char *text)
	{
		bool written = false;
		if (cursor < end)
		{
			const int length = Com_sprintf(cursor, int(end - cursor), "%s", text);
			if (length > 0)
			{
				cursor += length;
				written = true;
			}
			else
				*cursor = 0;
		}
		return written;
	}
};

struct eventAccumulator
{
	int controllerIndex;
	jsonWriter json;
	int matchDepth;
	char unknown34;
	bool ok;
	char unknown36[0x50 - 0x36];
	char *matchStart;
	char unknown58[0x68 - 0x58];
	int matchCount;
	unsigned long long matchId;
	char unknown78[8];

	bool validConfig();
	bool writeCategoryValue(char *category, char *value, bool raw);
	void endMatch();
	bool canFlush();
	bool flush();
	void startMatch();
};
static_assert(__builtin_offsetof(eventAccumulator, json) == 8 && sizeof(eventAccumulator) == 0x80);
static_assert(__builtin_offsetof(eventAccumulator, json.depth) == 0x28);
static_assert(__builtin_offsetof(eventAccumulator, ok) == 0x35);
static_assert(__builtin_offsetof(eventAccumulator, matchCount) == 0x68);

extern eventAccumulator g_eventAccumulator[];
extern bool s_demoShutdownInProgress;
extern const dvar_t *g_disablePostMatchEvents;
extern int s_utcOffset;
extern const char *const s_lastUploadTimeStat;  // "elitePostMatchRecordLastUploadTime"
extern ddlState_t s_gamerProfileState;
extern unsigned char s_gamerProfileBuffers[][0x7D3];
int DDL_Lookup_MoveTo(const ddlState_t *searchState, const char *name, ddlState_t *resultState);
void GamerProfile_SetUInt(int controllerIndex, ddlState_t *state, unsigned int value, unsigned char *buffer);
extern "C" long long _time64(long long *);

void *dwGetTwitchService(int controllerIndex);
int bdLobbyService_getStatus(void *service);
bool LiveStats_CompareStatsVsStableBuffer(ControllerIndex_t controllerIndex, bool verify);
void LiveStorage_WritePlayerStats(ControllerIndex_t controllerIndex);
bool LiveMetPlayer_UploadMetPlayerListNeeded(ControllerIndex_t controllerIndex);
void LiveMetPlayer_UploadMetPlayerList(ControllerIndex_t controllerIndex);

static bool Live_Connected(ControllerIndex_t controllerIndex) { return s_winUserData[controllerIndex].signInState == 2; }
static bool Live_SignedIn(ControllerIndex_t controllerIndex)
{
	// the lobby's state is 8 bytes before the record (src/cgame_mp/cg_servercmds_mp.cpp)
	return reinterpret_cast<const int *>(&s_winUserData[controllerIndex])[-2] == 6 &&
	       bdLobbyService_getStatus(dwGetTwitchService(controllerIndex)) == 2;
}

void eventAccumulator::startMatch()
{
	if (!validConfig() || !ok)
		return;
	if (!matchCount && !json.depth)
	{
		json.beginObject();
		json.logDepth = json.depth;
		ok = json.write("\"pm\":");
	}
	matchStart = json.cursor;
	if (matchCount > 0)
		ok = json.write(",");
	json.beginObject();
	matchDepth = json.depth;
	writeCategoryValue(va("\"m\":%llu", matchId), nullptr, true);
}

// 1401B35B0
void CL_UploadStatsForController(ControllerIndex_t controllerIndex)
{
	if (!Live_Connected(controllerIndex) || !Live_SignedIn(controllerIndex) || !Live_Connected(controllerIndex))
		return;
	if (int(demo.state) != 2 && !s_demoShutdownInProgress)
	{
		eventAccumulator &log = g_eventAccumulator[controllerIndex];
		log.startMatch();
		LiveStats_CompareStatsVsStableBuffer(controllerIndex, false);
		if (Live_Connected(controllerIndex) && Live_SignedIn(controllerIndex) &&
		    LiveStorage_StatsReadyToWrite(controllerIndex))
			LiveStorage_WritePlayerStats(controllerIndex);
		T6_STATS_UPLOADED(controllerIndex);
		log.endMatch();
		if (!Store_DvarGetBool(g_disablePostMatchEvents) && log.canFlush() && log.flush())
		{  // GamerProfile_SetInt (inlined)
			const int controller = log.controllerIndex;
			const unsigned int now = int(_time64(nullptr)) + s_utcOffset;
			ddlState_t state;
			if (DDL_Lookup_MoveTo(&s_gamerProfileState, s_lastUploadTimeStat, &state))
				GamerProfile_SetUInt(controller, &state, now, s_gamerProfileBuffers[controller]);
		}
	}
	if (LiveMetPlayer_UploadMetPlayerListNeeded(controllerIndex))
		LiveMetPlayer_UploadMetPlayerList(controllerIndex);
}
#endif
