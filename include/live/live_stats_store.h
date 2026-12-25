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
	STATS_LOCATION_FORCE_NORMAL = 1,
	STATS_LOCATION_BACKUP = 2,
	STATS_LOCATION_STABLE = 3,
	STATS_LOCATION_OTHERPLAYER = 4,
};

enum playerStatsKeyIndex_t
{
	MP_PLAYERSTATSKEY_RANKXP = 0,
	MP_PLAYERSTATSKEY_PLEVEL = 1,
	MP_PLAYERSTATSKEY_COUNT = 40,
};

// What the anti-cheat compares a stat's change with: 0 for a limit that isn't tested
struct statsDelta_t
{
	int minDelta;
	int maxDelta;
};

// A row of mp/statDeltas.csv: a stat whose changes are checked
struct statsDeltaRow_t
{
	ddlState_t searchState;
	int oldValue[1];  // by controller, when the stable copy was made
	statsDelta_t reportDelta;
	statsDelta_t clampDelta;
	statsDelta_t dropDelta;
	bool isValid;
	bool isValueValid;
	int clientTrackerCol;  // trackerColumn_e
	int serverTrackerCol;
};
static_assert(sizeof(statsDeltaRow_t) == 0x48, "statsDeltaRow_t");
static_assert(__builtin_offsetof(statsDeltaRow_t, dropDelta) == 0x34, "statsDeltaRow_t.dropDelta");
static_assert(__builtin_offsetof(statsDeltaRow_t, isValid) == 0x3C, "statsDeltaRow_t.isValid");

enum { MAX_STATS_DELTAS = 64 };
extern statsDeltaRow_t s_statDeltas[MAX_STATS_DELTAS];

extern const char *playerStatKeys[MP_PLAYERSTATSKEY_COUNT];

extern "C" ddlState_t s_playerStatsRootState;  // what the server's LiveStats_GetRootDDLState returns
extern ddlState_t g_statsPlayerState;          // at PlayerStatsList
extern ddlState_t g_statsUnlocksState;         // at the unlock counts, by unlock index
extern ddlState_t g_statsGametypeState;        // at PlayerStatsByGameType
extern ddlState_t g_statsItemState;            // at ItemStats
extern ddlState_t g_statsAttachmentsState;     // at Attachments
extern ddlState_t g_statsGroupState;           // at GroupStats
extern ddlState_t g_statsCacState;             // at CacLoadouts
extern ddlState_t g_statsRankXPState;          // at PlayerStatsList.RANKXP.StatValue
extern "C" const ddlDef_t *store_playerStatsSchema;  // the server's g_statsDDL
extern int s_UTCOffset;                        // live_storage.cpp: from this computer's clock to the server's
extern const dvar_t *tu8_nullStatsBuffer;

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

static inline int Store_DvarGetInt(const dvar_t *dvar)
{
	if (!dvar)
		return 0;
	if (dvar->type == DVAR_TYPE_INT || dvar->type == DVAR_TYPE_ENUM)
		return dvar->current.integer;
	if (dvar->type == DVAR_TYPE_BOOL)
		return dvar->current.enabled;
	if (dvar->type == DVAR_TYPE_FLOAT)
		return (int)dvar->current.value;
	return atoi(dvar->current.string);
}

// 008D9FC0  live/live_stats.cpp:429 (inlined; the test for Zombies is gone from the multiplayer exe): a public online game
inline bool LiveStats_ShouldSetStats()
{
	return Com_SessionMode_IsMode(SESSIONMODE_ONLINE) && !Com_SessionMode_IsMode(SESSIONMODE_PRIVATE);
}

static inline float Store_DvarGetFloat(const dvar_t *dvar)
{
	if (!dvar)
		return 0.0f;
	if (dvar->type == DVAR_TYPE_FLOAT)
		return dvar->current.value;
	if (dvar->type == DVAR_TYPE_INT)
		return (float)dvar->current.integer;
	return (float)atof(dvar->current.string);
}

// The checks the Store inlines before every LiveStorage_GetStatsBufferWithCaller: no buffer while the stats aren't
// there and tu8_nullStatsBuffer is on.
static inline unsigned char *Store_GetStatsBuffer(ControllerIndex_t controllerIndex, const char *file, const char *func,
                                                  int line, statsLocation location)
{
	if (!LiveStorage_VerifyStatsPresent(controllerIndex, location, file, func, line) &&
	    Store_DvarGetBool(tu8_nullStatsBuffer))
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

extern "C" long long _time64(long long *timer);

// 008E5740  live/live_storage.cpp:2609 (inlined)
static inline int LiveStorage_GetUTC() { return (int)_time64(nullptr) + s_UTCOffset; }

// The roots of the custom classes in the player's stats, for the kind of match
extern ddlState_t g_statsCustomMatchCacState;  // at customMatchCacLoadouts
extern ddlState_t g_statsLeagueCacState;       // at leagueCacLoadouts
#endif
