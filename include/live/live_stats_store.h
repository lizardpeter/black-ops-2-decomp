// live/live_stats.cpp, live/live_storage.cpp: the player's stats as the unlock code reads them (Store builds).
#pragma once
#ifdef T6_STORE

#include <stdlib.h>

#include "ddl/ddl_state.h"
#include "qcommon/qcommon.h"
#include "universal/dvar.h"

enum statsLocation
{
	STATS_LOCATION_NORMAL = 0,
	STATS_LOCATION_STABLE = 3,  // as the match started
	STATS_LOCATION_OTHERPLAYER = 4,
};

enum playerStatsKeyIndex_t
{
	MP_PLAYERSTATSKEY_RANKXP = 0,
	MP_PLAYERSTATSKEY_PLEVEL = 1,
	MP_PLAYERSTATSKEY_COUNT = 40,
};

extern const char *playerStatKeys[MP_PLAYERSTATSKEY_COUNT];

extern "C" ddlState_t s_playerStatsRootState;  // what the server's LiveStats_GetRootDDLState returns
extern ddlState_t g_statsPlayerState;          // at PlayerStatsList
extern ddlState_t g_statsUnlocksState;         // at the unlock counts, by unlock index
extern const dvar_t *live_disablestatsupload;

bool LiveStorage_StatsReadyToWrite(ControllerIndex_t controllerIndex);
bool LiveStorage_VerifyStatsPresent(ControllerIndex_t controllerIndex, statsLocation location, const char *file,
                                    const char *func, int line);
// What is left of the server's LiveStorage_GetStatsBufferWithCaller once its checks are inlined into the callers.
unsigned char *LiveStorage_GetStatsBufferWithCaller(ControllerIndex_t controllerIndex, statsLocation location,
                                                    bool create);
unsigned int LiveStats_GetIntPlayerStat(ControllerIndex_t controllerIndex, const char *statName);
unsigned int LiveStats_GetIntPlayerStatFromBuffer(const char *statName, unsigned char *buffer);
int LiveStats_GetXp(ControllerIndex_t controllerIndex);
int LiveStats_MoveToWeaponStatPath(ddlState_t *resultState, int itemIndex, const char *statName, const char *statType);
int LiveStats_MoveToGroupStatPath(ddlState_t *resultState, int groupIndex, const char *statName, const char *statType);
int LiveStats_MoveToAttachmentStatPath(ddlState_t *resultState, int attachmentIndex, const char *statName,
                                       const char *statType);
// The server's has a fifth parameter, whether to look in the zombies' stats, that this caller sets to false.
int LiveStats_MoveToGameTypeStatPath(ddlState_t *resultState, const char *statName, const char *statType,
                                     int gameTypeIndex);
int CL_GetRankForXp(int xp);

// A bool dvar as the Store reads it inline: an unregistered one is false.
static inline bool Store_DvarGetBool(const dvar_t *dvar)
{
	if (!dvar)
		return false;
	if (dvar->type == DVAR_TYPE_BOOL)
		return dvar->current.enabled;
	return atoi(dvar->current.string) != 0;
}

// The checks the Store inlines before every LiveStorage_GetStatsBufferWithCaller: no buffer while the stats aren't
// there and live_disablestatsupload is on.
static inline unsigned char *Store_GetStatsBuffer(ControllerIndex_t controllerIndex, const char *file, const char *func,
                                                  int line, statsLocation location)
{
	if (!LiveStorage_VerifyStatsPresent(controllerIndex, location, file, func, line) &&
	    Store_DvarGetBool(live_disablestatsupload))
		return nullptr;
	return LiveStorage_GetStatsBufferWithCaller(controllerIndex, location, true);
}

// 008DE610  live/live_stats.cpp:8150 (inlined)
static inline int LiveStats_GetPrestige(ControllerIndex_t controllerIndex)
{
	if (!LiveStorage_StatsReadyToWrite(controllerIndex))
		return 0;
	return LiveStats_GetIntPlayerStat(controllerIndex, "PLEVEL");
}

// 008E02F0  live/live_stats.cpp:8132 (inlined)
static inline int LiveStats_GetRank(ControllerIndex_t controllerIndex)
{
	if (!LiveStorage_StatsReadyToWrite(controllerIndex))
		return 0;
	return CL_GetRankForXp(LiveStats_GetXp(controllerIndex));
}

// 008DA600  live/live_stats.cpp:1123 (inlined)
static inline int LiveStats_GetPlayerStatByKeyFromBuffer(playerStatsKeyIndex_t key, unsigned char *buffer)
{
	if (!buffer)
		return 0;
	return LiveStats_GetIntPlayerStatFromBuffer(playerStatKeys[key], buffer);
}
#endif
