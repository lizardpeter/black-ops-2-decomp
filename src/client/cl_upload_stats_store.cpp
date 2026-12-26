// client/cl_main.cpp (Store builds): CL_UploadStatsForController, which saves the player's stats as the game leaves a
// match, whatever ended it (its one caller is CL_Disconnect). The server has no client half; the names are the Xbox 360
// client MAP's (823D21E0). Black Ops II's Elite event log, eventAccumulator, gets a line for the match around it, whose
// methods the Store inlines some of: startMatch 8287EC18, flushCheck 8287E498.
//
// T6_STATS_UPLOADED(controller): what the enhanced build does with the stats (enhanced/client/cl_upload_stats.cpp).
#if defined(T6_STORE) && !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
#include "live/live.h"
#include "live/live_eventaccumulator_store.h"
#include "live/live_stats_store.h"
#include "ddl/ddl_state.h"
#include "demo/demo.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

#ifndef T6_STATS_UPLOADED
#define T6_STATS_UPLOADED(controller)
#endif

extern bool s_demoShutdownInProgress;
extern const dvar_t *g_disablePostMatchEvents;
extern const char *const s_lastUploadTimeStat;  // "elitePostMatchRecordLastUploadTime"
extern ddlState_t s_gamerProfileState;
extern unsigned char g_gamerProfiles[][0x7D3];
int DDL_Lookup_MoveTo(const ddlState_t *searchState, const char *name, ddlState_t *resultState);
bool Store_SetProfileInt(ControllerIndex_t controllerIndex, ddlState_t *state, int value, unsigned char *buffer);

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
	if (!validConfig() || !writer.writeStatus)
		return;
	if (!numMatches && !writer.objectCounter)
	{
		writer.beginObject();
		writer.matchObjectLevel = writer.objectCounter;
		writer.writeStatus = writer.write("\"pm\":");
	}
	match.startPos = writer.currentPos;
	if (numMatches > 0)
		writer.writeStatus = writer.write(",");
	writer.beginObject();
	writer.categoryObjectLevel = writer.objectCounter;
	writeCategoryValue(va("\"m\":%llu", fileID), false, true);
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
			const ControllerIndex_t controller = ControllerIndex_t(log.controllerIndex);
			const unsigned int now = LiveStorage_GetUTC();
			ddlState_t state;
			if (DDL_Lookup_MoveTo(&s_gamerProfileState, s_lastUploadTimeStat, &state))
				Store_SetProfileInt(controller, &state, now, g_gamerProfiles[controller]);
		}
	}
	if (LiveMetPlayer_UploadMetPlayerListNeeded(controllerIndex))
		LiveMetPlayer_UploadMetPlayerList(controllerIndex);
}
#endif
