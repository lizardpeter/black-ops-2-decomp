// live/live_stats.cpp (Store builds): the player's stats. Where a stat is, reading and writing it, the match history and
// probation kept with it, and the console commands. The server's prints and asserts are gone.
#define T6_SOURCE "live/live_stats.cpp"
#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "bgame/bg_unlockables_store.h"
#include "bgame/bg_weapons_attachment_store.h"
#include "live/live.h"
#include "live/live_storage_store.h"
#include "live/live_user_store.h"
#include "qcommon/com_gamemodes_store.h"
#include "server/server.h"
#include "universal/com_hash_store.h"
#include "universal/com_stringtable_store.h"

// the path in the Store's own build
#define LIVE_STATS_CPP "d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\live\\live_stats.cpp"

int Cmd_Argc();
const char *Cmd_Argv(int argIndex);
void Dvar_SetIntFromSource(const dvar_t *dvar, int value, DvarSetSource source);

extern const char *s_attachmentNames[ATTACHMENT_TYPE_COUNT] __asm__("t6s@bgame/bg_weapons_attachment.cpp@@s_attachmentNames");
const char *CL_GetChallengeStatName(challengeTableRow_t *challengeRow, int index);

enum msgLocErrType_t
{
	LOCMSG_SAFE = 0,
	LOCMSG_NOERR = 1,
};
const char *SEH_LocalizeTextMessage(const char *pszInputBuffer, const char *pszMessageType, msgLocErrType_t errType);

int LiveStorage_ValidateWithDDL(ControllerIndex_t controllerIndex, statsLocation location);  // live_storage.cpp
int LiveTracker_WriteByID(int column, unsigned long long xuid, int value);
int LiveTracker_GetColumnByName(const char *name);
int CL_GetRankForXp(int xp);
challengeTableRow_t *CL_FindFirstWeaponChallengeRow(int challengeType, int statNameHash, int itemIndex);
challengeTableRow_t *CL_FindFirstChallengeRow(int challengeType, int statNameHash, int index);
challengeTableRow_t *CL_GetNextCompletedChallenge(int minVal, int maxVal, int rank, int pLevel,
                                                  challengeTableRow_t *challengeRow, int index);
extern "C" void *DB_FindXAssetHeader(int type, const char *name, bool errorIfMissing);
void SV_CacheClientStatChange(ClientNum_t clientNum, ddlState_t *searchState);

extern const dvar_t *tu7_skipStableStats;
extern const dvar_t *tu6_writeStatsXUIDOnGameStart;
extern const dvar_t *probation_version;
extern const dvar_t *probation_public_enabled;
extern const dvar_t *probation_league_enabled;
extern const dvar_t *probation_public_probationThreshold;
extern const dvar_t *probation_league_probationThreshold;
extern const dvar_t *probation_public_probationTime;
extern const dvar_t *probation_league_probationTime;
extern const ddlDef_t *g_classSetsDDL;
extern "C" unsigned char *svs_clients;  // name made up: svs.clients
extern bool s_ffotdProcessed;
extern bool s_stableStatsBufferInitialized[1];  // by controller
extern ddlState_t g_statsEmblemState;   // at emblemstats
extern ddlState_t g_statsWeaponState;   // at weaponstats
extern ddlState_t g_statsClanTagState;  // at clantagstats
extern ddlState_t g_statsConsoleState;  // at consoleinfo

extern const dvar_t *classVersionNumber;
extern const dvar_t *probation_public_timeoutScalar;
extern const dvar_t *probation_public_kickScalar;
extern const dvar_t *probation_public_quitScalar;
extern const dvar_t *probation_public_forgiveCount;
extern const dvar_t *probation_league_timeoutScalar;
extern const dvar_t *probation_league_kickScalar;
extern const dvar_t *probation_league_quitScalar;
extern const dvar_t *probation_league_forgiveCount;

enum demonwareFlags_e
{
	DEMONWARE_FLAGS_SEASONPASS_SENT = 0,
	DEMONWARE_FLAGS_MISSING_PRESTIGE_FILE = 1,
	DEMONWARE_FLAGS_PRESTIGE_TOO_FAST = 2,
	DEMONWARE_FLAGS_UNLOCK_TOKEN_MISMATCH = 3,
	DEMONWARE_FLAGS_BAD_GAMERTAG = 4,
};

struct gameTypeRow_t
{
	int refHash;
	int hardcoreRefHash;
	unsigned int hardcoreAllowed : 1;
	unsigned int isValid : 1;
	unsigned int isParty : 1;
	unsigned int row : 7;
};
struct gameTypesTable_t
{
	gameTypeRow_t gameTypeRows[32];
	int numGameTypes;
};
static_assert(sizeof(gameTypesTable_t) == 0x184, "gameTypesTable_t");
extern gameTypesTable_t s_gameTypesTable;
extern int s_oldRankXp[1];  // by controller

int LiveStats_CanPerformStatOperation(ControllerIndex_t controllerIndex);
unsigned int LiveStats_GetIntPlayerStatByGameType(ControllerIndex_t controllerIndex, const char *gameType,
                                                  const char *statName);
bool LiveStats_SetIntPlayerStat(ControllerIndex_t controllerIndex, const char *statName, int value);
unsigned int LiveStats_GetIntPlayerBackupStatByKey(ControllerIndex_t controllerIndex, playerStatsKeyIndex_t key);
int LiveStats_GetStat(ControllerIndex_t controllerIndex, ddlState_t *searchState, statsLocation location,
                      ddlValue_t *result);
void LiveStats_SetDInt64Stat(ControllerIndex_t controllerIndex, ddlState_t *searchState, unsigned long long value);
unsigned long long LiveStats_ReadXUIDFromStatsBuffer(unsigned char *buff);
unsigned long long LiveStats_ReadXUIDFromStats(ControllerIndex_t controllerIndex);
bool LiveStats_WriteXUIDToStats(ControllerIndex_t controllerIndex);
bool LiveStats_GameHistory_MoveToHistory(unsigned char *liveStatsBuffer, const char *gameModeString,
                                         ddlState_t *matchHistorySearchState, unsigned int index);
bool LiveStats_GameHistory_MoveToCurrentHistory(unsigned char *liveStatsBuffer, ddlState_t *matchHistorySearchState,
                                                unsigned int *matchHistoryIndex);
int LiveStats_GetLastGameWeaponStat(unsigned char *liveStatsBuffer, unsigned char *oldStatsBuffer, const char *statName,
                                    int itemIndex);
const char *LiveStats_GetGameTypeName(int index);
bool LiveStats_ParsePathToState(const char *path, ddlState_t *state);
float LiveStats_Probation_GetProbationPoints(ControllerIndex_t controllerIndex, eGameModes gamemode,
                                             ddlState_t &matchHistorySearchState, unsigned int &probationMatchCount,
                                             unsigned int (&probationMatchs)[32]);
void LiveStats_CheckPrestigeFiles(ControllerIndex_t controllerIndex);
void LiveStats_CheckUnlockTokens(ControllerIndex_t controllerIndex);

#define LiveStats_GetBuffer(controllerIndex, func, line, location) \
	Store_GetStatsBuffer(controllerIndex, LIVE_STATS_CPP, func, line, location)

// 00857790  ddl/ddl_api.cpp:967 (inlined): from one state down a list of names, passing over the ones that are null
static int DDL_MoveToPath(const ddlState_t *searchState, ddlState_t *resultState, int depth, const char *const *ddlPath)
{
	ddlState_t tempState;
	if (!ddlPath[0] || !DDL_Lookup_MoveTo(searchState, ddlPath[0], &tempState))
		return 0;
	for (int i = 1; i < depth; ++i)
	{
		if (ddlPath[i] && tempState.member && !DDL_Lookup_MoveTo(&tempState, ddlPath[i], &tempState))
			return 0;
	}
	*resultState = tempState;
	return 1;
}

// 008DA000  live/live_stats.cpp:737 (inlined)
static unsigned int LiveStats_GetIntPlayerStatInternal(int pathDepth, const char *const *statPath, unsigned char *buffer)
{
	ddlState_t searchState;
	ddlValue_t result;
	if (!DDL_MoveToPath(&s_playerStatsRootState, &searchState, pathDepth, statPath) ||
	    !DDL_GetValue(&searchState, &result, buffer))
		return 0;
	return result.uintValue;
}

// 008D6B10  live/live_stats.cpp:1986 (inlined; the server's also has one for private Zombies matches)
static const char *LiveStats_GameHistory_GetModeName()
{
	if (Com_GameMode_IsMode(GAMEMODE_PUBLIC_MATCH))
		return "PUBLICMATCH";
	if (Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH))
		return "LEAGUEMATCH";
	return "";
}

static const char *GameModeName(eGameModes gamemode)  // name made up: inline in the server's probation functions too
{
	return gamemode == GAMEMODE_PUBLIC_MATCH ? "PUBLICMATCH" : "LEAGUEMATCH";
}

// 008D65A0  live/live_stats.cpp:553 (140591180)
int LiveStats_GetStat(ControllerIndex_t controllerIndex, ddlState_t *searchState, statsLocation location,
                      ddlValue_t *result)
{
	if (!searchState || !searchState->member || !result || !LiveStats_CanPerformStatOperation(controllerIndex))
		return 0;
	unsigned char *buffer = LiveStats_GetBuffer(controllerIndex, "LiveStats_GetStat", 0x246, location);
	return DDL_GetValue(searchState, result, buffer);
}

// 008DA1D0  live/live_stats.cpp:814 (140591280)
unsigned int LiveStats_GetIntPlayerStatFromBuffer(const char *statName, unsigned char *buffer)
{
	const char *statPath[3] = {"PlayerStatsList", statName, "statValue"};
	return LiveStats_GetIntPlayerStatInternal(3, statPath, buffer);
}

// 008DA230  live/live_stats.cpp:865 (140591380)
unsigned int LiveStats_GetIntPlayerStat(ControllerIndex_t controllerIndex, const char *statName)
{
	unsigned char *buffer =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_GetIntPlayerStat", 0x36F, STATS_LOCATION_NORMAL);
	return LiveStats_GetIntPlayerStatFromBuffer(statName, buffer);
}

// live/live_stats.cpp (140591400); the server only has it inline, in LiveStats_GetTotalMatchesPlayed (008DD5D0)
unsigned int LiveStats_GetIntPlayerStatByGameType(ControllerIndex_t controllerIndex, const char *gameType,
                                                  const char *statName)
{
	unsigned char *buffer =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_GetIntPlayerStatByGameType", 0x375, STATS_LOCATION_NORMAL);
	const char *statPath[4] = {"PlayerStatsByGameType", gameType, statName, "statValue"};
	return LiveStats_GetIntPlayerStatInternal(4, statPath, buffer);
}

// live/live_stats.cpp (140591580); the server only has it inline, in LiveStats_StatAddByNameCmd (008DA930)
bool LiveStats_SetIntPlayerStat(ControllerIndex_t controllerIndex, const char *statName, int value)
{
	const char *statPath[3] = {"PlayerStatsList", statName, "StatValue"};
	unsigned char *buffer =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_SetIntPlayerStat", 0x448, STATS_LOCATION_NORMAL);
	ddlState_t searchState;
	return DDL_MoveToPath(&s_playerStatsRootState, &searchState, 3, statPath) &&
	       DDL_SetInt(&searchState, value, buffer) != 0;
}

// live/live_stats.cpp (1405916B0); the server only has it inline, in LiveStats_ValidateStatsBackup (008DD930)
unsigned int LiveStats_GetIntPlayerBackupStatByKey(ControllerIndex_t controllerIndex, playerStatsKeyIndex_t key)
{
	unsigned char *buffer =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_GetIntPlayerBackupStatByKey", 0x47C, STATS_LOCATION_BACKUP);
	return LiveStats_GetIntPlayerStatFromBuffer(playerStatKeys[key], buffer);
}

// 008D68F0  live/live_stats.cpp:1248 (1405918B0)
void LiveStats_SetDInt64Stat(ControllerIndex_t controllerIndex, ddlState_t *searchState, unsigned long long value)
{
	if (!LiveStats_CanPerformStatOperation(controllerIndex))
		return;
	DDL_SetInt64(searchState, value,
	             LiveStats_GetBuffer(controllerIndex, "LiveStats_SetDInt64Stat", 0x4F7, STATS_LOCATION_NORMAL));
}

// 008DA930  live/live_stats.cpp:1501 (1405920A0)
// stataddbyname <stat name> <value>. Unlike the server's, does nothing until the stats are there.
void LiveStats_StatAddByNameCmd()
{
	if (Cmd_Argc() < 2 || !LiveStorage_StatsReadyToWrite(CONTROLLER_INDEX_0))
		return;
	const int value = LiveStats_GetIntPlayerStat(CONTROLLER_INDEX_0, Cmd_Argv(1));
	const int added = value + atoi(Cmd_Argv(2));
	LiveStats_SetIntPlayerStat(CONTROLLER_INDEX_0, Cmd_Argv(1), added);
}

// 008DAA00  live/live_stats.cpp:1517 (1405921B0)
// statgetbynameindvar <stat name> <dvar>
void LiveStats_StatGetByNameInDvarCmd()
{
	if (Cmd_Argc() < 2)
		return;
	const char *statName = Cmd_Argv(1);
	int value = 0;
	if (LiveStorage_StatsReadyToWrite(CONTROLLER_INDEX_0))
		value = LiveStats_GetIntPlayerStat(CONTROLLER_INDEX_0, statName);
	const char *dvarName = Cmd_Argv(2);
	if (dvarName && *dvarName)
	{
		const dvar_t *dvar = Dvar_FindMalleableVar(dvarName);
		if (dvar)
		{
			Dvar_SetIntFromSource(dvar, value, DVAR_SOURCE_INTERNAL);
			return;
		}
	}
	_Dvar_RegisterInt(dvarName, value, -0x7FFFFFFF - 1, 0x7FFFFFFF, 0x4000, "");
}

// 008D6A40  live/live_stats.cpp:1721 (inlined)
static unsigned int LiveStats_GetItemStat(ddlState_t *searchStateStats, const char *statMember, unsigned char *buffer)
{
	ddlState_t searchState;
	if (!DDL_MoveTo(searchStateStats, &searchState, 1, statMember))
		return 0;
	return DDL_GetUInt(&searchState, buffer);
}

// 008DAC10  live/live_stats.cpp:1749 (1405924F0): how much of a weapon's stat came in between two copies of the stats
int LiveStats_GetLastGameWeaponStat(unsigned char *liveStatsBuffer, unsigned char *oldStatsBuffer, const char *statName,
                                    int itemIndex)
{
	ddlState_t searchStateStats;
	DDL_MoveTo(&s_playerStatsRootState, &searchStateStats, 4, "ItemStats", va("%d", itemIndex), "stats", statName);
	if (!liveStatsBuffer || !oldStatsBuffer || !searchStateStats.member)
		return 0;
	const unsigned int liveValue = LiveStats_GetItemStat(&searchStateStats, "statValue", liveStatsBuffer);
	return liveValue - LiveStats_GetItemStat(&searchStateStats, "statValue", oldStatsBuffer);
}

// 008DB300  live/live_stats.cpp:2074 (140592890)
// A value that can't be read is written anyway, plus one: the original's local is not set then.
bool LiveStats_GameHistory_IncCompletionStat(ControllerIndex_t localControllerIndex, const char *gameModeString,
                                             const char *gameTypeString, const char *statName)
{
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 4, "gameHistory", gameModeString, "modeHistory", gameTypeString))
		return false;
	unsigned char *buffer = LiveStats_GetBuffer(localControllerIndex, "LiveStats_GameHistory_IncCompletionStat", 0x841,
	                                            STATS_LOCATION_NORMAL);
	ddlState_t statState;
	if (!buffer || !DDL_MoveTo(&searchState, &statState, 1, statName))
		return false;
	ddlValue_t value;
	DDL_GetValue(&statState, &value, buffer);
	return DDL_SetInt(&statState, value.intValue + 1, buffer) != 0;
}

// 008DBA90  live/live_stats.cpp:2451 (1405930F0): to the match being played, if its start was recorded
bool LiveStats_GameHistory_MoveToCurrentHistory(unsigned char *liveStatsBuffer, ddlState_t *matchHistorySearchState,
                                                unsigned int *matchHistoryIndex)
{
	const char *gameModeString = LiveStats_GameHistory_GetModeName();
	ddlState_t gameHistorySearchState;
	ddlState_t searchState;
	ddlValue_t matchHistoryIndexValue;
	if (!DDL_MoveTo(&s_playerStatsRootState, &gameHistorySearchState, 2, "gameHistory", gameModeString) ||
	    !DDL_MoveTo(&gameHistorySearchState, &searchState, 1, "currentMatchHistoryIndex") ||
	    !DDL_GetValue(&searchState, &matchHistoryIndexValue, liveStatsBuffer) ||
	    !DDL_MoveTo(&gameHistorySearchState, matchHistorySearchState, 1, "matchHistory"))
		return false;
	*matchHistoryIndex = matchHistoryIndexValue.uintValue;
	if (!DDL_MoveTo(&gameHistorySearchState, matchHistorySearchState, 2, "matchHistory",
	                va("%d", matchHistoryIndexValue.uintValue)))
		return false;
	ddlState_t startingTimeState;
	return DDL_MoveTo(matchHistorySearchState, &startingTimeState, 1, "startingTime") &&
	       DDL_GetUInt(&startingTimeState, liveStatsBuffer) != 0;
}

// 008DBC60  live/live_stats.cpp:2500 (1405932D0)
// Reads the current match's index, as the server's, only to fail when it can't.
bool LiveStats_GameHistory_MoveToHistory(unsigned char *liveStatsBuffer, const char *gameModeString,
                                         ddlState_t *matchHistorySearchState, unsigned int index)
{
	ddlState_t gameHistorySearchState;
	ddlState_t searchState;
	ddlValue_t matchHistoryIndexValue;
	return DDL_MoveTo(&s_playerStatsRootState, &gameHistorySearchState, 2, "gameHistory", gameModeString) &&
	       DDL_MoveTo(&gameHistorySearchState, &searchState, 1, "currentMatchHistoryIndex") &&
	       DDL_GetValue(&searchState, &matchHistoryIndexValue, liveStatsBuffer) &&
	       DDL_MoveTo(&gameHistorySearchState, matchHistorySearchState, 2, "matchHistory", va("%d", index));
}

// 008D6E40  live/live_stats.cpp:2614 (140593920): what each way of leaving a match counts for, by quit type
void LiveStats_Probation_GetProbationQuitTypeCost(eGameModes gamemode, float (&quitTypeCost)[5])
{
	quitTypeCost[0] = 1.0f;
	if (gamemode == GAMEMODE_PUBLIC_MATCH)
	{
		quitTypeCost[1] = Store_DvarGetFloat(probation_public_timeoutScalar);
		quitTypeCost[2] = Store_DvarGetFloat(probation_public_kickScalar);
		quitTypeCost[3] = Store_DvarGetFloat(probation_public_quitScalar);
	}
	else
	{
		quitTypeCost[1] = Store_DvarGetFloat(probation_league_timeoutScalar);
		quitTypeCost[2] = Store_DvarGetFloat(probation_league_kickScalar);
		quitTypeCost[3] = Store_DvarGetFloat(probation_league_quitScalar);
	}
	quitTypeCost[4] = 0.0f;
}

// 008DC190  live/live_stats.cpp:2742 (140593AC0)
bool LiveStats_Probation_MoveToMatchHistory(ControllerIndex_t controllerIndex, const char *gameModeString,
                                            ddlState_t &matchHistorySearchState, unsigned int &firstIndex, int &totalCount)
{
	unsigned char *buffer = LiveStats_GetBuffer(controllerIndex, "LiveStats_Probation_MoveToMatchHistory", 0xADB,
	                                            STATS_LOCATION_NORMAL);
	ddlState_t gameHistorySearchState;
	ddlState_t searchState;
	ddlValue_t matchHistoryIndexValue;
	if (!buffer || !DDL_MoveTo(&s_playerStatsRootState, &gameHistorySearchState, 2, "gameHistory", gameModeString) ||
	    !DDL_MoveTo(&gameHistorySearchState, &searchState, 1, "currentMatchHistoryIndex") ||
	    !DDL_GetValue(&searchState, &matchHistoryIndexValue, buffer) ||
	    !DDL_MoveTo(&gameHistorySearchState, &matchHistorySearchState, 1, "matchHistory"))
		return false;
	firstIndex = matchHistoryIndexValue.uintValue;
	totalCount = matchHistorySearchState.member->arraySize;
	return true;
}

// 008DCB60  live/live_stats.cpp:3056 (140594650): marks the last of the matches that led to a probation forgiven
void LiveStats_Probation_ForgiveProbation(ControllerIndex_t controllerIndex, eGameModes gamemode,
                                          ddlState_t &matchHistorySearchState, unsigned int &probationMatchCount,
                                          unsigned int (&probationMatchs)[32])
{
	const char *gameModeString = GameModeName(gamemode);
	unsigned char *buffer = LiveStats_GetBuffer(controllerIndex, "LiveStats_Probation_ForgiveProbation", 0xC14,
	                                            STATS_LOCATION_NORMAL);
	if (!buffer)
		return;
	int forgiveCount = Store_DvarGetInt(gamemode == GAMEMODE_LEAGUE_MATCH ? probation_league_forgiveCount
	                                                                      : probation_public_forgiveCount);
	const int matchCount = probationMatchCount;
	if (matchCount < forgiveCount)
		forgiveCount = matchCount;
	for (int index = matchCount - 1; index >= (int)probationMatchCount - forgiveCount; --index)
	{
		LiveStats_GameHistory_MoveToHistory(buffer, gameModeString, &matchHistorySearchState, probationMatchs[index]);
		ddlState_t searchState;
		if (DDL_MoveTo(&matchHistorySearchState, &searchState, 1, "forgiven"))
			DDL_SetInt(&searchState, 1, buffer);
	}
}

// 008DD8B0  live/live_stats.cpp:3926 (140595250)
void LiveStats_SetLobbyPopup(ControllerIndex_t controllerIndex)
{
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 2, "AfterActionReportStats", "lobbyPopup"))
		return;
	DDL_SetString(&searchState, "none",
	              LiveStats_GetBuffer(controllerIndex, "LiveStats_SetLobbyPopup", 0xF7C, STATS_LOCATION_NORMAL));
}

// 008DDB30  live/live_stats.cpp:4733 (1405961A0): what the anti-cheat will compare the stats with
void LiveStats_StoreOriginalValues(ControllerIndex_t controllerIndex, unsigned char *statsBuffer)
{
	if (!statsBuffer)
		return;
	s_oldRankXp[controllerIndex] = LiveStats_GetXp(controllerIndex);
	for (int i = 0; i < MAX_STATS_DELTAS; ++i)
	{
		statsDeltaRow_t *row = &s_statDeltas[i];
		if (!row->isValid)
			continue;
		ddlValue_t result;
		if (DDL_GetValue(&row->searchState, &result, statsBuffer))
		{
			row->oldValue[controllerIndex] = result.intValue;
			row->isValueValid = true;
		}
		else
		{
			row->isValueValid = false;
		}
	}
}

// 008DE2A0  live/live_stats.cpp:5636 (140598270): the challenge's count, for every weapon of its group it doesn't leave out
void LiveStats_ResetWeaponChallenges(ControllerIndex_t controllerIndex, const char *statName, const char *statType,
                                     challengeTableRow_t *challengeRow)
{
	for (int itemIndex = 0; itemIndex < MAX_UNLOCKABLE_ITEMS; ++itemIndex)
	{
		const itemInfo_t *item = &s_unlockableItems.itemTable[itemIndex];
		if (!item->isValid || item->isNullItem || item->group != challengeRow->group ||
		    (challengeRow->excludeItemsMask[itemIndex >> 5] & (1u << (itemIndex & 31))))
			continue;
		ddlState_t searchState;
		// not the statType passed in: the Store compiled the function for the one it is always called with
		DDL_MoveTo(&g_statsItemState, &searchState, 4, va("%d", itemIndex), "stats",
		           CL_GetChallengeStatName(challengeRow, itemIndex), "challengeValue");
		DDL_SetUInt(&searchState, 0,
		            LiveStats_GetBuffer(controllerIndex, "LiveStats_ResetWeaponChallenges", 0x162E,
		                                STATS_LOCATION_NORMAL));
	}
}

// 008DE3B0  live/live_stats.cpp:5904 (140598D90)
void LiveStats_IncrementPlayerLeanMatchesCount(ControllerIndex_t controllerIndex)
{
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 1, "matches_lean_used"))
		return;
	const unsigned int count = DDL_GetUInt(
	    &searchState,
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_IncrementPlayerLeanMatchesCount", 0x1743, STATS_LOCATION_NORMAL));
	if (count >= 0xFFFF)
		return;
	DDL_SetInt(&searchState, count + 1,
	           LiveStats_GetBuffer(controllerIndex, "LiveStats_IncrementPlayerLeanMatchesCount", 0x1746,
	                               STATS_LOCATION_NORMAL));
}

// 008D7C10  live/live_stats.cpp:7586 (140599AE0)
// Without the server's prints nothing is left of the value it reads.
void LiveStats_StatReadDDLCommand(int cmdArgcStartPos, statsLocation statsLoc)
{
	if (!store_playerStatsSchema)
		return;
	ddlState_t state;
	DDL_Reset(&state, store_playerStatsSchema);
	if (!DDL_GetStateForCmdPath(&state, cmdArgcStartPos, Cmd_Argc()) ||
	    !LiveStats_CanPerformStatOperation(CONTROLLER_INDEX_0))
		return;
	ddlValue_t result;
	DDL_GetValue(&state, &result, LiveStats_GetBuffer(CONTROLLER_INDEX_0, "LiveStats_StatReadDDLCommand", 0x1DFC, statsLoc));
}

// 008D7DD0  live/live_stats.cpp:7727 (140599CA0)
// statWriteDDL <path> <value>; localize: the value is a message to translate
void LiveStats_StatWriteDDLCmdInternal(bool localize, bool)
{
	if (!store_playerStatsSchema)
		return;
	ddlState_t state;
	DDL_Reset(&state, store_playerStatsSchema);
	if (Cmd_Argc() < 3 || !DDL_GetStateForCmdPath(&state, 1, Cmd_Argc() - 1) ||
	    !LiveStats_CanPerformStatOperation(CONTROLLER_INDEX_0))
		return;
	unsigned char *buffer = LiveStats_GetBuffer(CONTROLLER_INDEX_0, "LiveStats_StatWriteDDLCmdInternal", 0x1E8D,
	                                            STATS_LOCATION_NORMAL);
	const char *value = Cmd_Argv(Cmd_Argc() - 1);
	if (localize && value)
	{
		const char *localized = SEH_LocalizeTextMessage(value, "stat write string", LOCMSG_NOERR);
		if (localized && *localized)
			value = localized;
	}
	DDL_SetValue(&state, value, buffer);
}

// 008D7F30  live/live_stats.cpp:7887 (140599E40)
void LiveStats_ClearCustomClassWarning(ControllerIndex_t controllerIndex)
{
	ddlState_t searchState = g_statsCacState;
	if (!DDL_MoveTo(&g_statsCacState, &searchState, 1, "classWarningDisplayed"))
		return;
	unsigned char *buffer =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_ClearCustomClassWarning", 0x1F05, STATS_LOCATION_NORMAL);
	DDL_SetValue(&searchState, "1", buffer);
}

// 008D8070  live/live_stats.cpp:7914 (140599F00)
bool LiveStats_CheckClassVersion(ControllerIndex_t controllerIndex)
{
	ddlState_t searchState = g_statsCacState;
	if (!DDL_MoveTo(&g_statsCacState, &searchState, 1, "loadoutVersion"))
		return false;
	const int classVersion = Store_DvarGetInt(classVersionNumber);
	unsigned char *buffer =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_CheckClassVersion", 0x1F20, STATS_LOCATION_NORMAL);
	return classVersion == (int)DDL_GetUInt(&searchState, buffer);
}

// 008DE460  live/live_stats.cpp:7929 (14059A070)
int LiveStats_GetClanTagFeature(ControllerIndex_t controllerIndex)
{
	ddlState_t searchState;
	if (!LiveStorage_StatsReadyToWrite(controllerIndex) ||
	    !DDL_MoveTo(&s_playerStatsRootState, &searchState, 2, "clanTagStats", "selectedFeature"))
		return 0;
	return DDL_GetUInt(&searchState, LiveStats_GetBuffer(controllerIndex, "LiveStats_GetClanTagFeature", 0x1F3B,
	                                                     STATS_LOCATION_NORMAL));
}

// live/live_stats.cpp (14059A3E0); the server only has it inline, in LiveStats_StoreOriginalValues (008DDB30)
int LiveStats_GetXp(ControllerIndex_t controllerIndex)
{
	return DDL_GetUInt(&g_statsRankXPState,
	                   LiveStats_GetBuffer(controllerIndex, "LiveStats_GetXp", 0x1FD6, STATS_LOCATION_NORMAL));
}

// 008D82C0  live/live_stats.cpp:8456 (14059A6A0)
bool LiveStats_WriteXUIDToStats(ControllerIndex_t controllerIndex)
{
	const unsigned long long myXuid = s_winUserData[controllerIndex].xuid;
	ddlState_t searchState;
	if (!myXuid || !DDL_MoveTo(&s_playerStatsRootState, &searchState, 1, "PlayerXUID"))
		return false;
	LiveStats_SetDInt64Stat(controllerIndex, &searchState, myXuid);
	return true;
}

// 008D83E0  live/live_stats.cpp:8497 (14059A710)
unsigned long long LiveStats_ReadXUIDFromStatsBuffer(unsigned char *buff)
{
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 1, "PlayerXUID"))
		return 0;
	return DDL_GetInt64(&searchState, buff);
}

// live/live_stats.cpp (14059A780); the server only has it inline, in LiveStats_CheckXUIDAndReport (008DAAC0)
unsigned long long LiveStats_ReadXUIDFromStats(ControllerIndex_t controllerIndex)
{
	return LiveStats_ReadXUIDFromStatsBuffer(
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_ReadXUIDFromStats", 0x2178, STATS_LOCATION_NORMAL));
}

// 008D8630  live/live_stats.cpp:9613 (14059D0D0), LiveStats_MoveToDemonwareFlags (008D85F0) inlined
void LiveStats_SetDemonwareFlag(ControllerIndex_t controllerIndex, demonwareFlags_e flag, int value)
{
	unsigned char *buffer =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_SetDemonwareFlag", 0x25C4, STATS_LOCATION_NORMAL);
	if (!buffer)
		return;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 2, "demonwareFlags", va("%d", flag)))
		return;
	DDL_SetInt(&searchState, value, buffer);
	LiveStorage_WritePlayerStats(controllerIndex);
}

// 008DF140  live/live_stats.cpp:9741 (14059DA70)
void LiveStats_DoSecurityChecksCmd()
{
	LiveStats_CheckPrestigeFiles(CONTROLLER_INDEX_0);
	LiveStats_CheckUnlockTokens(CONTROLLER_INDEX_0);
}

// 008D8C10  live/live_stats.cpp:9987 (14059EAD0): spends a prestige token on another custom class
void LiveStats_PrestigeAddCACCmd()
{
	unsigned char *buffer = LiveStats_GetBuffer(CONTROLLER_INDEX_0, "LiveStats_PrestigeAddCACCmd", 0x2772,
	                                            STATS_LOCATION_NORMAL);
	if (buffer && BG_UnlockablesSpendPrestigeToken(buffer, PRESTIGE_TOKEN_EXTRA_CAC))
		LiveStorage_WritePlayerStats(CONTROLLER_INDEX_0);
}

// 008DF470  live/live_stats.cpp:10317 (14059EE70)
int LiveStats_MoveToGameTypeStatPath(ddlState_t *resultState, const char *statName, const char *statType,
                                     int gameTypeIndex)
{
	const char *gameType = LiveStats_GetGameTypeName(gameTypeIndex);
	if (!gameType)
		return 0;
	if (statType)
		return DDL_MoveTo(&g_statsGametypeState, resultState, 3, gameType, statName, statType);
	return DDL_MoveTo(&g_statsGametypeState, resultState, 2, gameType, statName);
}

// 008D90A0  live/live_stats.cpp:10356 (14059F0E0)
int LiveStats_MoveToWeaponStatPath(ddlState_t *resultState, int itemIndex, const char *statName, const char *statType)
{
	if (statType)
		return DDL_MoveTo(&g_statsItemState, resultState, 4, va("%d", itemIndex), "stats", statName, statType);
	return DDL_MoveTo(&g_statsItemState, resultState, 3, va("%d", itemIndex), "stats", statName);
}

// bgame/bg_weapons_attachment.cpp's BG_GetAttachmentName (inlined): only one past the last has no name
static const char *AttachmentName(int attachmentIndex)
{
	return attachmentIndex == ATTACHMENT_TYPE_COUNT ? nullptr : s_attachmentNames[attachmentIndex];
}

// 008D9260  live/live_stats.cpp:10400 (14059F190)
int LiveStats_MoveToAttachmentStatPath(ddlState_t *resultState, int attachmentIndex, const char *statName,
                                       const char *statType)
{
	if (statType)
		return DDL_MoveTo(&g_statsAttachmentsState, resultState, 4, AttachmentName(attachmentIndex), "stats", statName,
		                  statType);
	return DDL_MoveTo(&g_statsAttachmentsState, resultState, 3, AttachmentName(attachmentIndex), "stats", statName);
}

// bgame/bg_unlockable_items_mp.cpp's BG_UnlockablesGetItemGroupName (inlined)
static const char *GroupName(unsigned int groupIndex)
{
	return groupIndex < ITEMGROUP_COUNT ? s_itemGroupNames[groupIndex] : nullptr;
}

// 008D9380  live/live_stats.cpp:10430 (14059F230)
int LiveStats_MoveToGroupStatPath(ddlState_t *resultState, int groupIndex, const char *statName, const char *statType)
{
	if (statType)
		return DDL_MoveTo(&g_statsGroupState, resultState, 4, GroupName(groupIndex), "stats", statName, statType);
	return DDL_MoveTo(&g_statsGroupState, resultState, 3, GroupName(groupIndex), "stats", statName);
}

// 008D9790  live/live_stats.cpp:11001 (14059F2D0), LiveStats_SetMOTDViewed (008D96D0) inlined
// setMOTDViewed <version>: the message of the day seen, and when
void LiveStats_SetMOTDViewedCmd()
{
	if (Cmd_Argc() != 2)
		return;
	const int viewVersion = atoi(Cmd_Argv(1));
	const int viewTime = LiveStorage_GetUTC();
	unsigned char *buffer =
	    LiveStats_GetBuffer(CONTROLLER_INDEX_0, "LiveStats_SetMOTDViewed", 0x2B4F, STATS_LOCATION_NORMAL);
	if (!buffer)
		return;
	ddlState_t state;
	if (DDL_Lookup_MoveTo(&s_playerStatsRootState, "motdViewTime", &state))
		DDL_SetIntMasked(&state, viewTime, buffer);
	if (DDL_Lookup_MoveTo(&s_playerStatsRootState, "motdVersionViewed", &state))
		DDL_SetIntMasked(&state, viewVersion, buffer);
}

// 008D9D00  live/live_stats.cpp:11860 (1405A1AB0)
// A game type's place in the table by name, its hardcore variant's 32 on; -1 if there is none
int LiveStats_GetGameTypeIndex(const char *gameType, bool isHardcore)
{
	const int hash = Com_HashString(gameType);
	for (int i = 0; i < s_gameTypesTable.numGameTypes; ++i)
	{
		const gameTypeRow_t *row = &s_gameTypesTable.gameTypeRows[i];
		if (row->refHash == hash)
			return isHardcore && !row->hardcoreAllowed ? -1 : i + 32 * isHardcore;
	}
	return -1;
}

// 008D9D90  live/live_stats.cpp:11884 (1405A1B60): the same by a name that has the hardcore variant's "hc" in it
int LiveStats_GetGameTypeIndexFromRef(const char *gameTypeRef)
{
	const int hash = Com_HashString(gameTypeRef);
	for (int i = 0; i < s_gameTypesTable.numGameTypes; ++i)
	{
		if (s_gameTypesTable.gameTypeRows[i].refHash == hash)
			return i;
		if (s_gameTypesTable.gameTypeRows[i].hardcoreRefHash == hash)
			return i + 32;
	}
	return -1;
}

// 008D9E50  live/live_stats.cpp:11937 (1405A1C10): in one buffer for all, so only good until the next call
extern char s_gameTypeName[64];  // LiveStats_GetGameTypeName's gameTypeName
const char *LiveStats_GetGameTypeName(int index)
{
	if ((unsigned int)index >= 64)
		return nullptr;
	const bool isHardcore = index >= 32;
	const gameTypeRow_t *row = &s_gameTypesTable.gameTypeRows[isHardcore ? index - 32 : index];
	if (!row->isValid || (isHardcore && !row->hardcoreAllowed))
		return nullptr;
	const StringTable *table = StringTable_GetCoreAsset(CORE_TABLE_GAMETYPES, "mp/gametypesTable.csv");
	if (isHardcore)
		I_strncpyz(s_gameTypeName, "hc", sizeof(s_gameTypeName));
	else
		s_gameTypeName[0] = 0;
	I_strncat(s_gameTypeName, sizeof(s_gameTypeName), StringTable_GetColumnValueForRow(table, row->row, 1));
	return s_gameTypeName;
}

// 008DA6C0  live/live_stats.cpp:1314 (1405919C0): takes back what the stats were when the match began
void LiveStats_RestoreStatsFromStable(ControllerIndex_t controllerIndex)
{
	const unsigned long long xuid =
	    LiveStats_ReadXUIDFromStatsBuffer(LiveStats_GetBuffer(controllerIndex, "LiveStats_RestoreStatsFromStable", 0x531,
	                                                          STATS_LOCATION_STABLE));
	if (xuid != s_winUserData[controllerIndex].xuid || !LiveStorage_ValidateWithDDL(controllerIndex, STATS_LOCATION_STABLE) ||
	    !LiveStats_GetBuffer(controllerIndex, "LiveStats_RestoreStatsFromStable", 0x532, STATS_LOCATION_STABLE))
		return;
	unsigned char *stableStats =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_RestoreStatsFromStable", 0x534, STATS_LOCATION_STABLE);
	memcpy(LiveStorage_GetStatsBufferWithCaller(controllerIndex, STATS_LOCATION_NORMAL, false), stableStats,
	       PLAYER_STATS_BUFFER_SIZE);
}

// 008DAAC0  live/live_stats.cpp:1584 (1405922B0)
bool LiveStats_CheckXUIDAndReport(ControllerIndex_t controllerIndex)
{
	enum
	{
		TRACKER_FAILED_STATS_XUID_CURRENT = 98,  // names made up: the user, whose stats they were, and stats of nobody
		TRACKER_FAILED_STATS_XUID_SAVED = 99,
		TRACKER_FAILED_STATS_XUID_ZERO = 100,
	};
	const unsigned long long myXuid = s_winUserData[controllerIndex].xuid;
	const unsigned long long statsXuid = LiveStats_ReadXUIDFromStats(controllerIndex);
	if (statsXuid == myXuid)
		return true;
	if (statsXuid)
	{
		LiveTracker_WriteByID(TRACKER_FAILED_STATS_XUID_CURRENT, myXuid, 1);
		LiveTracker_WriteByID(TRACKER_FAILED_STATS_XUID_SAVED, statsXuid, 1);
	}
	else
	{
		LiveTracker_WriteByID(TRACKER_FAILED_STATS_XUID_ZERO, myXuid, 1);
	}
	return false;
}

// 008DFF90  live/live_stats.cpp:1613 (140592330): a copy of the stats from before the match
void LiveStats_MakeStableStatsBuffer(ControllerIndex_t controllerIndex)
{
	if (Store_DvarGetBool(tu7_skipStableStats) &&
	    (Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK) || Com_SessionMode_IsMode(SESSIONMODE_OFFLINE)))
		return;
	if (!LiveStats_CheckXUIDAndReport(controllerIndex) && Store_DvarGetBool(tu6_writeStatsXUIDOnGameStart))
		LiveStats_WriteXUIDToStats(controllerIndex);
	const unsigned char *statsBuffer =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_MakeStableStatsBuffer", 0x678, STATS_LOCATION_NORMAL);
	if (!statsBuffer)
		return;
	memcpy(LiveStorage_GetStatsBufferWithCaller(controllerIndex, STATS_LOCATION_STABLE, true), statsBuffer,
	       PLAYER_STATS_BUFFER_SIZE);
	controllerNetworkData[controllerIndex].stableStatsBuffer.statsFetched = true;
	LiveStats_StoreOriginalValues(controllerIndex, LiveStats_GetBuffer(controllerIndex, "LiveStats_MakeStableStatsBuffer",
	                                                                   0x685, STATS_LOCATION_STABLE));
	s_stableStatsBufferInitialized[controllerIndex] = true;
}

// 008D6970  live/live_stats.cpp:1702 (inlined). A member that isn't found is written wherever the state is left.
static void LiveStats_SetItemStat(ddlState_t *searchStateStats, const char *statMember, unsigned char *buffer,
                                  unsigned int value)
{
	if (!buffer)
		return;
	ddlState_t searchState;
	DDL_MoveTo(searchStateStats, &searchState, 1, statMember);
	DDL_SetInt(&searchState, value, buffer);
}

// 008DACF0  live/live_stats.cpp:1778 (140592670)
// The weapon with the most kills of the last match (of those, the longest in use), and its accuracy in thousandths.
void LiveStats_UpdateBestWeaponIndexAAR(unsigned char *liveStatsBuffer, unsigned char *oldStatsBuffer)
{
	enum { LOADOUTSLOT_PRIMARY_WEAPON = 0, LOADOUTSLOT_SECONDARY_WEAPON = 10 };
	int maxKills = 0;
	int maxTimeUsed = 0;
	int bestItemIndex = 0;
	for (int itemIndex = 0; itemIndex < MAX_UNLOCKABLE_ITEMS; ++itemIndex)
	{
		const itemInfo_t *item = &s_unlockableItems.itemTable[itemIndex];
		if (!item->isValid || item->isNullItem ||
		    (item->loadoutSlot != LOADOUTSLOT_PRIMARY_WEAPON && item->loadoutSlot != LOADOUTSLOT_SECONDARY_WEAPON) ||
		    !liveStatsBuffer || !oldStatsBuffer)
			continue;
		const int kills = LiveStats_GetLastGameWeaponStat(liveStatsBuffer, oldStatsBuffer, "kills", itemIndex);
		const int timeUsed = LiveStats_GetLastGameWeaponStat(liveStatsBuffer, oldStatsBuffer, "timeused", itemIndex);
		if (kills > maxKills || (kills == maxKills && timeUsed > maxTimeUsed))
		{
			maxKills = kills;
			maxTimeUsed = timeUsed;
			bestItemIndex = itemIndex;
		}
	}
	const int shots = LiveStats_GetLastGameWeaponStat(liveStatsBuffer, oldStatsBuffer, "shots", bestItemIndex);
	const int hits = LiveStats_GetLastGameWeaponStat(liveStatsBuffer, oldStatsBuffer, "hits", bestItemIndex);
	const int accuracy = shots ? 1000 * hits / shots : 1000;
	ddlState_t searchStateStats;
	DDL_MoveTo(&s_playerStatsRootState, &searchStateStats, 1, "AfterActionReportStats");
	LiveStats_SetItemStat(&searchStateStats, "bestWeaponIndex", liveStatsBuffer, bestItemIndex);
	DDL_MoveTo(&s_playerStatsRootState, &searchStateStats, 1, "AfterActionReportStats");
	LiveStats_SetItemStat(&searchStateStats, "bestWeaponAccuracy", liveStatsBuffer, accuracy);
}

// 008D6B60  live/live_stats.cpp:2177 (inlined)
static unsigned int LiveStats_GameHistory_GetMatchStatUInt(ddlState_t *matchHistorySearchState,
                                                           unsigned char *liveStatsBuffer, const char *key)
{
	ddlState_t searchState;
	return DDL_MoveTo(matchHistorySearchState, &searchState, 1, key) ? DDL_GetUInt(&searchState, liveStatsBuffer) : 0;
}

// 008D6C10, 008D6D00  live/live_stats.cpp:2230, 2262 (inlined): clientNum is a client of this server that is told of
// the change, or none
static void LiveStats_GameHistory_SetMatchStatUInt(ClientNum_t clientNum, ddlState_t *matchHistorySearchState,
                                                   unsigned char *liveStatsBuffer, const char *key, unsigned int value)
{
	ddlState_t searchState;
	if (DDL_MoveTo(matchHistorySearchState, &searchState, 1, key) && DDL_SetInt(&searchState, value, liveStatsBuffer) &&
	    clientNum != INVALID_CLIENT_INDEX)
		SV_CacheClientStatChange(clientNum, &searchState);
}
static void LiveStats_GameHistory_SetMatchStatFloat(ClientNum_t clientNum, ddlState_t *matchHistorySearchState,
                                                    unsigned char *liveStatsBuffer, const char *key, float value)
{
	ddlState_t searchState;
	if (DDL_MoveTo(matchHistorySearchState, &searchState, 1, key) && DDL_SetFloat(&searchState, value, liveStatsBuffer) &&
	    clientNum != INVALID_CLIENT_INDEX)
		SV_CacheClientStatChange(clientNum, &searchState);
}

// 008DBD40  live/live_stats.cpp:2534 (1405933C0): the server records how a client's match ended, once
void LiveStats_GameHistory_FinishMatch(ClientNum_t clientNum, int finishType, int kills, int deaths, int score,
                                       int scoreboardPosition, float teamScoreRatio)
{
	if (!LiveStats_ShouldSetStats())
		return;
	unsigned char *stats = reinterpret_cast<client_t *>(svs_clients)[clientNum].stats;
	ddlState_t matchState;
	unsigned int matchHistoryIndex;
	if (!LiveStats_GameHistory_MoveToCurrentHistory(stats, &matchState, &matchHistoryIndex) ||
	    LiveStats_GameHistory_GetMatchStatUInt(&matchState, stats, "endingTime"))
		return;
	LiveStats_GameHistory_SetMatchStatUInt(clientNum, &matchState, stats, "endingTime", LiveStorage_GetUTC());
	LiveStats_GameHistory_SetMatchStatUInt(clientNum, &matchState, stats, "quitType", finishType);
	LiveStats_GameHistory_SetMatchStatUInt(clientNum, &matchState, stats, "score", score);
	LiveStats_GameHistory_SetMatchStatUInt(clientNum, &matchState, stats, "kills", kills);
	LiveStats_GameHistory_SetMatchStatUInt(clientNum, &matchState, stats, "deaths", deaths);
	LiveStats_GameHistory_SetMatchStatUInt(clientNum, &matchState, stats, "scoreboardPosition", scoreboardPosition);
	LiveStats_GameHistory_SetMatchStatFloat(clientNum, &matchState, stats, "teamScoreRatio", teamScoreRatio);
}

// 008DBEF0  live/live_stats.cpp:2584 (140593690): the player's own, when the server didn't
void LiveStats_GameHistory_FinishMatch(ControllerIndex_t controllerIndex, int finishType)
{
	if (!LiveStats_ShouldSetStats())
		return;
	unsigned char *stats =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_GameHistory_FinishMatch", 0xA38, STATS_LOCATION_NORMAL);
	ddlState_t matchState;
	unsigned int matchHistoryIndex;
	if (!stats || !LiveStats_GameHistory_MoveToCurrentHistory(stats, &matchState, &matchHistoryIndex) ||
	    LiveStats_GameHistory_GetMatchStatUInt(&matchState, stats, "endingTime"))
		return;
	LiveStats_GameHistory_SetMatchStatUInt(INVALID_CLIENT_INDEX, &matchState, stats, "endingTime", LiveStorage_GetUTC());
	LiveStats_GameHistory_SetMatchStatUInt(INVALID_CLIENT_INDEX, &matchState, stats, "quitType", finishType);
	LiveStats_GameHistory_SetMatchStatUInt(INVALID_CLIENT_INDEX, &matchState, stats, "score", 0);
	LiveStats_GameHistory_SetMatchStatUInt(INVALID_CLIENT_INDEX, &matchState, stats, "kills", 0);
	LiveStats_GameHistory_SetMatchStatUInt(INVALID_CLIENT_INDEX, &matchState, stats, "deaths", 0);
	LiveStats_GameHistory_SetMatchStatUInt(INVALID_CLIENT_INDEX, &matchState, stats, "scoreboardPosition", 0);
	LiveStats_GameHistory_SetMatchStatFloat(INVALID_CLIENT_INDEX, &matchState, stats, "teamScoreRatio", 0.0f);
}

// 008DC460  live/live_stats.cpp:2824 (140593C30), LiveStats_GameHistory_ClearMatchStats (008DC2E0) inlined
// A newer probation_version forgets every match so far.
void LiveStats_Probation_ValidateProbationVersion(ControllerIndex_t controllerIndex, eGameModes gamemode)
{
	unsigned char *buffer = LiveStats_GetBuffer(controllerIndex, "LiveStats_Probation_ValidateProbationVersion", 0xB29,
	                                            STATS_LOCATION_NORMAL);
	const char *gameModeString = GameModeName(gamemode);
	ddlState_t probationSearchState;
	ddlState_t searchState;
	ddlValue_t version;
	if (!buffer || !DDL_MoveTo(&s_playerStatsRootState, &probationSearchState, 2, "probation", gameModeString) ||
	    !DDL_MoveTo(&probationSearchState, &searchState, 1, "version") || !DDL_GetValue(&searchState, &version, buffer) ||
	    version.intValue >= Store_DvarGetInt(probation_version))
		return;
	version.intValue = Store_DvarGetInt(probation_version);
	DDL_SetValue(&searchState, version, buffer);
	if (LiveStats_ShouldSetStats())
	{
		buffer = LiveStats_GetBuffer(controllerIndex, "LiveStats_GameHistory_ClearMatchStats", 0xB0A, STATS_LOCATION_NORMAL);
		unsigned int firstIndex = 0;
		int totalCount = 0;
		ddlState_t matchState;
		if (buffer &&
		    LiveStats_Probation_MoveToMatchHistory(controllerIndex, gameModeString, matchState, firstIndex, totalCount))
		{
			for (int i = 0; i < totalCount; ++i)
			{
				const int index = (int)(firstIndex - i) < 0 ? firstIndex + (totalCount - i) : firstIndex - i;
				LiveStats_GameHistory_MoveToHistory(buffer, gameModeString, &matchState, index);
				LiveStats_GameHistory_SetMatchStatUInt(INVALID_CLIENT_INDEX, &matchState, buffer, "startingTime", 0);
				LiveStats_GameHistory_SetMatchStatUInt(INVALID_CLIENT_INDEX, &matchState, buffer, "endingTime", 0);
			}
		}
	}
	LiveStorage_WritePlayerStats(controllerIndex);
}

// 008DC700  live/live_stats.cpp:2935 (1405941D0)
bool LiveStats_Probation_ShouldCheckProbation(ControllerIndex_t controllerIndex, eGameModes gamemode)
{
	return LiveStats_ShouldSetStats() && LiveStorage_StatsReadyToWrite(controllerIndex) &&
	       (Store_DvarGetBool(probation_public_enabled) || gamemode != GAMEMODE_PUBLIC_MATCH) &&
	       (Store_DvarGetBool(probation_league_enabled) || gamemode != GAMEMODE_LEAGUE_MATCH);
}

// 008DC040  live/live_stats.cpp:2694 (1405947F0): puts who quit too many matches on probation for a while
bool LiveStats_Probation_CheckForProbation(ControllerIndex_t controllerIndex, eGameModes gamemode, bool)
{
	if (!LiveStorage_StatsReadyToWrite(controllerIndex) || !LiveStats_Probation_ShouldCheckProbation(controllerIndex, gamemode))
		return false;
	unsigned int probationMatchCount = 0;
	unsigned int probationMatchs[32];
	ddlState_t matchState;
	const float points =
	    LiveStats_Probation_GetProbationPoints(controllerIndex, gamemode, matchState, probationMatchCount, probationMatchs);
	if (points < Store_DvarGetFloat(gamemode == GAMEMODE_LEAGUE_MATCH ? probation_league_probationThreshold
	                                                                  : probation_public_probationThreshold))
		return false;
	const float minutes =
	    Store_DvarGetFloat(gamemode == GAMEMODE_LEAGUE_MATCH ? probation_league_probationTime : probation_public_probationTime);
	unsigned char *buffer =
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_Probation_GiveProbation", 0xAA7, STATS_LOCATION_NORMAL);
	ddlState_t probationState;
	ddlState_t searchState;
	if (buffer && DDL_MoveTo(&s_playerStatsRootState, &probationState, 2, "probation", GameModeName(gamemode)) &&
	    DDL_MoveTo(&probationState, &searchState, 1, "timeWhenProbationIsDone"))
	{
		const int now = LiveStorage_GetUTC();
		DDL_SetInt(&searchState, now + (int)(long long)(minutes * 60.0f), buffer);
		ddlValue_t count;
		if (DDL_MoveTo(&probationState, &searchState, 1, "count") && DDL_GetValue(&searchState, &count, buffer))
			DDL_SetInt(&searchState, count.intValue + 1, buffer);
	}
	LiveStats_Probation_ForgiveProbation(controllerIndex, gamemode, matchState, probationMatchCount, probationMatchs);
	LiveStorage_WritePlayerStats(controllerIndex);
	return true;
}

// 008E0F40  live/live_stats.cpp:5727 (140598A10)
// The challenge of a row's kind the player is at: the last tier done, or the first that isn't. -1 for none.
int LiveStats_GetCurrentChallengeIndex(ControllerIndex_t controllerIndex, unsigned short challengeIndex, int index)
{
	if (challengeIndex >= MAX_CHALLENGES || s_challengeTableInfo.challengeRowIndices[challengeIndex] == -1)
		return -1;
	challengeTableRow_t *row = &s_challengeTableInfo.challengeTable[s_challengeTableInfo.challengeRowIndices[challengeIndex]];
	challengeTableRow_t *firstRow = row->type == 1
	                                    ? CL_FindFirstWeaponChallengeRow(row->type, row->statNameHash, index)
	                                    : CL_FindFirstChallengeRow(row->type, row->statNameHash, index);
	if (!firstRow)
		return -1;
	const char *statType = row->isLifeTime ? "statValue" : "challengeValue";
	const char *statName = CL_GetChallengeStatName(row, index);
	ddlState_t searchState;
	int found;
	switch (row->type)
	{
	case 0:
		found = DDL_MoveTo(&g_statsPlayerState, &searchState, 2, statName, statType);
		break;
	case 1:
		found = LiveStats_MoveToWeaponStatPath(&searchState, index, statName, statType);
		break;
	case 2:
		found = LiveStats_MoveToGameTypeStatPath(&searchState, statName, statType, index);
		break;
	case 3:
		found = LiveStats_MoveToGroupStatPath(&searchState, index, statName, statType);
		break;
	case 4:
		found = LiveStats_MoveToAttachmentStatPath(&searchState, index, statName, statType);
		break;
	default:
		return -1;
	}
	if (!found)
		return -1;
	const unsigned int value = DDL_GetUInt(
	    &searchState,
	    LiveStats_GetBuffer(controllerIndex, "LiveStats_GetCurrentChallengeIndex", 0x16AF, STATS_LOCATION_NORMAL));
	const int rank = LiveStats_GetRank(controllerIndex);
	const int pLevel = LiveStats_GetPrestige(controllerIndex);
	const challengeTableRow_t *current = nullptr;
	const challengeTableRow_t *next = CL_GetNextCompletedChallenge(0, 0x7FFFFFFF, rank, pLevel, firstRow, index);
	while (next)
	{
		current = next;
		if (value < current->maxVal)
			break;
		next = CL_GetNextCompletedChallenge(current->maxVal, 0x7FFFFFFF, rank, pLevel, firstRow, index);
	}
	return current ? current->index : -1;
}

// 008D86A0  live/live_stats.cpp:9756 (14059DA90): what a reset of the stats leaves as it was
void LiveStats_BackupAllStats(unsigned char *fromBuffer, unsigned char *toBuffer)
{
	static const char *const names[] = {
	    "gameHistory", "probation", "skill_rating", "skill_variance", "gt_skill_rating", "gt_skill_variance",
	    "activeFriends", "numActiveFriends", "lastConsoleSave", "consoleInfo", "connectionID", "uploadBandwidth",
	    "demonwareFlags", "StatResetNotification", "lastConsoleSave", "bestLeague", "GameBookmarks",
	    "GameBookmarkIndex", "SessionRejoinTimestamp", "GameBookmarkIndex", "SessionRejoinSessionSecID",
	    "liveStreamingAuthUsername", "liveStreamingAuthToken", "motdVersionViewed", "motdViewTime",
	    "motdVersionViewed", "combatTrainingWins", "doubleXPGroups", "gfxDisplayInfo", "youtube", "eliteStats",
	    "DLC",
	};
	for (const char *name : names)
	{
		ddlState_t searchState;
		if (DDL_Lookup_MoveTo(&s_playerStatsRootState, name, &searchState))
			DDL_BitwiseCopy(&searchState, &searchState, fromBuffer, toBuffer);
	}
}

// 008D8CD0  live/live_stats.cpp:10026 (14059EB60): the stats the anti-cheat watches, from mp/statDeltas.csv
void LiveStats_BuildStatsDeltaTable()
{
	const StringTable *table;
	if (!s_ffotdProcessed)
		return;
	StringTable_GetAsset("mp/statDeltas.csv", &table);
	if (!table)
		return;
	for (int i = 0; i < MAX_STATS_DELTAS; ++i)
	{
		statsDeltaRow_t *delta = &s_statDeltas[i];
		const int row = StringTable_LookupRowNumForValue(table, 0, va("%d", i));
		if (row == -1)
			continue;
		const char *path = StringTable_GetColumnValueForRow(table, row, 1);
		if (!*path || !LiveStats_ParsePathToState(path, &delta->searchState))
			continue;
		delta->reportDelta.minDelta = atoi(StringTable_GetColumnValueForRow(table, row, 2));
		delta->reportDelta.maxDelta = atoi(StringTable_GetColumnValueForRow(table, row, 3));
		delta->clampDelta.minDelta = atoi(StringTable_GetColumnValueForRow(table, row, 4));
		delta->clampDelta.maxDelta = atoi(StringTable_GetColumnValueForRow(table, row, 5));
		delta->dropDelta.minDelta = atoi(StringTable_GetColumnValueForRow(table, row, 6));
		delta->dropDelta.maxDelta = atoi(StringTable_GetColumnValueForRow(table, row, 7));
		delta->clientTrackerCol = LiveTracker_GetColumnByName(StringTable_GetColumnValueForRow(table, row, 8));
		delta->serverTrackerCol = LiveTracker_GetColumnByName(StringTable_GetColumnValueForRow(table, row, 9));
		delta->isValid = true;
	}
}

struct ddlRoot_t
{
	const char *name;
	ddlDef_t *ddlDef;
};

// 008570F0  ddl/ddl_api.cpp:444 (inlined): the newest version of a definition
static const ddlDef_t *DDL_LoadAsset(const char *fileName)
{
	enum { ASSET_TYPE_DDL = 45 };
	const ddlRoot_t *root = static_cast<const ddlRoot_t *>(DB_FindXAssetHeader(ASSET_TYPE_DDL, fileName, true));
	if (!root)
		return nullptr;
	const ddlDef_t *newest = root->ddlDef;
	for (const ddlDef_t *def = root->ddlDef; def; def = def->next)
	{
		if (def->version > newest->version)
			newest = def;
	}
	return newest;
}

// 008D9870  live/live_stats.cpp:11727 (1405A14D0)
void LiveStats_SetupStates()
{
	store_playerStatsSchema = DDL_LoadAsset("ddl_mp/stats.ddl");
	DDL_Reset(&s_playerStatsRootState, store_playerStatsSchema);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "playerstatslist", &g_statsPlayerState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "unlocks", &g_statsUnlocksState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "emblemstats", &g_statsEmblemState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "weaponstats", &g_statsWeaponState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "playerstatsbygametype", &g_statsGametypeState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "ItemStats", &g_statsItemState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "Attachments", &g_statsAttachmentsState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "GroupStats", &g_statsGroupState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "clantagstats", &g_statsClanTagState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "consoleinfo", &g_statsConsoleState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "customMatchCacLoadouts", &g_statsCustomMatchCacState);
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "leagueCacLoadouts", &g_statsLeagueCacState);
	DDL_MoveTo(&s_playerStatsRootState, &g_statsRankXPState, 3, "PlayerStatsList", "RANKXP", "StatValue");
	DDL_Lookup_MoveTo(&s_playerStatsRootState, "CacLoadouts", &g_statsCacState);
	g_classSetsDDL = DDL_LoadAsset("ddl_mp/class_sets.ddl");
}

// 008D9A10  live/live_stats.cpp:11789 (1405A1730): the game types that are on, from mp/gametypesTable.csv
void LiveStats_InitGameTypes()
{
	memset(&s_gameTypesTable, 0, sizeof(s_gameTypesTable));
	const StringTable *table = StringTable_GetCoreAsset(CORE_TABLE_GAMETYPES, "mp/gametypesTable.csv");
	for (int row = 0; row < table->rowCount; ++row)
	{
		const char *isValid = StringTable_GetColumnValueForRow(table, row, 0);
		if (!*isValid || I_strcmp("0", isValid))
			continue;
		gameTypeRow_t *gameType = &s_gameTypesTable.gameTypeRows[s_gameTypesTable.numGameTypes];
		const char *name = StringTable_GetColumnValueForRow(table, row, 1);
		gameType->refHash = Com_HashString(name);
		int hardcoreRefHash = 0;
		if (!I_stricmp(StringTable_GetColumnValueForRow(table, row, 10), "yes"))
		{
			gameType->hardcoreAllowed = true;
			hardcoreRefHash = Com_HashString(va("hc%s", name));
		}
		gameType->hardcoreRefHash = hardcoreRefHash;
		gameType->isParty = !I_stricmp(StringTable_GetColumnValueForRow(table, row, 9), "party");
		gameType->row = row;
		gameType->isValid = true;
		++s_gameTypesTable.numGameTypes;
	}
}
#endif
