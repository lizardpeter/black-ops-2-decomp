// live/live_stats.cpp (Store builds): the player's stats. Where a stat is, reading and writing it, the match history and
// probation kept with it, and the console commands. The server's prints and asserts are gone.
#define T6_SOURCE "live/live_stats.cpp"
#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "bgame/bg_unlockables_store.h"
#include "bgame/bg_weapons_attachment_store.h"
#include "live/live.h"
#include "live/live_stats_store.h"
#include "qcommon/com_gamemodes_store.h"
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

// live_storage.cpp
void LiveStorage_WritePlayerStats(ControllerIndex_t controllerIndex);

extern const dvar_t *classVersionNumber;
extern const dvar_t *probation_public_timeoutScalar;
extern const dvar_t *probation_public_kickScalar;
extern const dvar_t *probation_public_quitScalar;
extern const dvar_t *probation_public_forgiveCount;
extern const dvar_t *probation_league_timeoutScalar;
extern const dvar_t *probation_league_kickScalar;
extern const dvar_t *probation_league_quitScalar;
extern const dvar_t *probation_league_forgiveCount;

enum { PLAYER_STATS_BUFFER_SIZE = 0xC400 };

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
#endif
