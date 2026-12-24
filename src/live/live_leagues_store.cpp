// live/live_leagues.cpp (Store builds): league files read, and the player's league statistics as they are fetched from
// and sent to the online service. The server's prints and asserts are gone.
#define T6_SOURCE "live/live_leagues.cpp"
#ifdef T6_STORE

#include <string.h>

#include "live/live.h"
#include "live/live_leagues_store.h"
#include "universal/com_tasks_store.h"
#include "universal/q_shared.h"

extern "C" int sscanf(const char *string, const char *format, ...);
extern "C" int _snprintf(char *buffer, size_t count, const char *format, ...);
void Sys_Error(const char *error, ...);
int Sys_Milliseconds();
int MSG_ReadLong(msg_t *msg);

extern const char *s_parseBuffer;
extern jsmntok_t *s_endToken;
extern char s_tokenString[128];  // GetTokenString's result
extern int s_leagueVersion;

// what an answer of the service is about (bdRemoteTask's, called, not inlined)
unsigned int bdRemoteTask_getErrorCode(const RemoteTask *task);
unsigned int bdRemoteTask_getNumResults(const RemoteTask *task);
unsigned int bdRemoteTask_getTotalNumResults(const RemoteTask *task);
enum
{
	BD_LEAGUE_SUBDIVISION_MISMATCH = 0x2008,
	BD_LEAGUE_CROSS_TEAM_STATS_WRITE_PREVENTED = 0x200C,
};
enum { DW_EVENT_LEAGUE = 100 };
void dwRecordEvent(ControllerIndex_t controllerIndex, int type, int flags, const void *data, int length);

// names made up (Store only): they tell the menus' scripts of the change
void LUI_LeagueChanged(ControllerIndex_t controllerIndex);
void LUI_LeagueLbDataFetched(ControllerIndex_t controllerIndex, LeagueLbData *lbData);
void LUI_LeagueTeamInfoFetched(ControllerIndex_t controllerIndex, unsigned long long teamID, bool isInLeague,
                               bool isInPlacement);

bool League_FetchTeamsListInternal(ControllerIndex_t controllerIndex, int offset, int numResults);
bool League_FetchLbDataByPivot(ControllerIndex_t controllerIndex, unsigned long long teamID,
                               unsigned long long subdivisionID, int numResults);

// 00692380  live/live_leagues.cpp:232 (140354A80): the token after one and all that is inside it
jsmntok_t *GetEndToken(jsmntok_t *token)
{
	const int size = token->size;
	if (token < s_endToken)
		++token;
	for (int i = 0; i < size; ++i)
		token = GetEndToken(token);
	return token;
}

// 00692540  live/live_leagues.cpp:298 (140354AC0): in one buffer for all; more than 127 characters are cut
const char *GetTokenString(const jsmntok_t *token)
{
	if (token->type != JSMN_KEY && token->type != JSMN_STRING && token->type != JSMN_PRIMITIVE)
		return "";
	int destsize = token->end - token->start + 1;
	if (destsize > (int)sizeof(s_tokenString))
		destsize = sizeof(s_tokenString);
	I_strncpyz(s_tokenString, s_parseBuffer + token->start, destsize);
	return s_tokenString;
}

// 00693F50  live/live_leagues.cpp:1933 (140358AF0)
void League_MSGReadStats(msg_t *msg, LeagueStats *stats)
{
	stats->rankPoints = MSG_ReadLong(msg);
	for (int i = 0; i < 8; ++i)
		stats->ints[i] = MSG_ReadLong(msg);
	for (int i = 0; i < 3; ++i)
	{
		// MSG_ReadFloat, inlined: one whose bits are all set counts as reading past the end
		int bits = MSG_ReadLong(msg);
		if (bits == -1)
		{
			msg->overflowed = 1;
			bits = 0xBF800000;  // -1.0f
		}
		memcpy(&stats->floats[i], &bits, sizeof(bits));
	}
}

// 00695FD0  live/live_leagues.cpp:2071 (140359310)
bool LeagueFetchSoloTeamIDSuccess(TaskRecord *task)
{
	const LeagueTeamsData *teamsData = static_cast<const LeagueTeamsData *>(task->payload);
	League_FetchTeamsListInternal(task->controllerIndex, teamsData->currTeamsListOffset, teamsData->numResultsToFetch);
	return true;
}

// 00694200  live/live_leagues.cpp:2663 (14035B280)
// "<version>,<division>[,<is solo>[,<name>]]": as many as the version says. No metadata: a solo team in no division.
bool ParseMetaData(unsigned char *metaData, int metaDataLength, int *divisionID, int *nameID, bool *isSolo)
{
	if (metaDataLength == 0)
	{
		*divisionID = 0;
		*nameID = -1;
		*isSolo = true;
		return true;
	}
	int version;
	int solo;
	const int count = sscanf(reinterpret_cast<const char *>(metaData), "%d,%d,%d,%d", &version, divisionID, &solo, nameID);
	if (count == 2 && version == 1)
	{
		*isSolo = true;
		*nameID = -1;
		return true;
	}
	if (count == 3 && version == 2)
	{
		*isSolo = solo == 1;
		*nameID = -1;
		return true;
	}
	if (count == 4 && version == 3)
	{
		*isSolo = solo == 1;
		return true;
	}
	return false;
}

// 00693DC0  live/live_leagues.cpp:1751 (League_Backoff, inlined): the wait before the next try
static void League_WorkSucceeded(ControllerIndex_t controllerIndex) { s_statsLookups[controllerIndex].backoffCount = 0; }
static void League_WorkFailed(ControllerIndex_t controllerIndex)
{
	StatsLookup *lookup = &s_statsLookups[controllerIndex];
	if (lookup->backoffCount < 10)
		++lookup->backoffCount;
	lookup->workCount += lookup->backoffCount;
}

// The subdivision that was fetched: its metadata, and it is the first one seen if there was none. (Inline in the two
// below; name made up.)
static bool League_TakeSubdivision(StatsLookup *lookup)
{
	lookup->divisionID = 0;
	if (!ParseMetaData(lookup->subdivision.m_metadata, lookup->subdivision.m_metadataLength, &lookup->divisionID,
	                   &lookup->nameID, &lookup->isSolo))
		return false;
	if (!lookup->previousSubdivisionID)
	{
		lookup->previousSubdivisionID = lookup->subdivision.m_subdivisionID;
		lookup->previousDivisionID = lookup->divisionID;
	}
	return true;
}

// 00696980  live/live_leagues.cpp:2712 (14035B340)
bool League_FetchSubdivisionSuccess(TaskRecord *task)
{
	StatsLookup *lookup = &s_statsLookups[task->controllerIndex];
	if (bdRemoteTask_getNumResults(task->remoteTask) == 0 || !League_TakeSubdivision(lookup))
	{
		lookup->state = STATS_STATE_ERROR;
		League_WorkFailed(task->controllerIndex);
		return true;
	}
	lookup->state = STATS_STATE_FETCHED_SUBDIVISION;
	League_WorkSucceeded(task->controllerIndex);
	return true;
}

// 00694330  live/live_leagues.cpp:2769 (14035B450): the stats go to the new subdivision from now on
bool League_RefetchSubdivisionSuccess(TaskRecord *task)
{
	StatsLookup *lookup = &s_statsLookups[task->controllerIndex];
	lookup->stats.m_subdivisionID = lookup->subdivision.m_subdivisionID;
	const bool taken = League_TakeSubdivision(lookup);
	lookup->state = STATS_STATE_DIRTY;
	if (taken)
		League_WorkSucceeded(task->controllerIndex);
	else
		League_WorkFailed(task->controllerIndex);
	return true;
}

// 00696B20  live/live_leagues.cpp:2819 (14035B570)
bool League_UploadStatsSuccess(TaskRecord *task)
{
	s_statsLookups[task->controllerIndex].state = STATS_STATE_FETCHED_SUBDIVISION;
	LUI_LeagueChanged(task->controllerIndex);
	League_WorkSucceeded(task->controllerIndex);
	return true;
}

// 00696B80  live/live_leagues.cpp:2834 (14035B5C0)
bool League_UploadStatsFailure(TaskRecord *task)
{
	StatsLookup *lookup = &s_statsLookups[task->controllerIndex];
	if (task->remoteTask && bdRemoteTask_getErrorCode(task->remoteTask) == BD_LEAGUE_SUBDIVISION_MISMATCH)
	{
		lookup->state = STATS_STATE_DIRTY_NEED_SUBDIVISION;
	}
	else
	{
		if (task->remoteTask &&
		    bdRemoteTask_getErrorCode(task->remoteTask) == BD_LEAGUE_CROSS_TEAM_STATS_WRITE_PREVENTED)
			Sys_Error("BD_LEAGUE_CROSS_TEAM_STATS_WRITE_PREVENTED for teamID %llx\n", lookup->stats.m_teamID);
		lookup->state = STATS_STATE_DIRTY;
	}
	League_WorkFailed(task->controllerIndex);
	return true;
}

// 00697100  live/live_leagues.cpp:3278 (14035C4B0)
bool League_FetchLbDataSuccess(TaskRecord *task)
{
	LeagueLbData *lbData = static_cast<LeagueLbData *>(task->payload);
	lbData->numResults = bdRemoteTask_getNumResults(task->remoteTask);
	lbData->totalResults = bdRemoteTask_getTotalNumResults(task->remoteTask);
	lbData->isUpdating = false;
	lbData->lastUpdated = Sys_Milliseconds();
	LUI_LeagueLbDataFetched(task->controllerIndex, lbData);
	return true;
}

// 006947D0  live/live_leagues.cpp:3376 (14035CDD0)
// A subdivision whose metadata can't be read is passed over.
bool League_FindTeamAndLeagueInFetchedData(ControllerIndex_t controllerIndex, unsigned long long teamID, int leagueID,
                                           unsigned long long *subdivisionID, bool *inPlacement)
{
	*inPlacement = false;
	for (int i = 0; i < MAX_LEAGUE_TEAMS; ++i)
	{
		LeagueTeamSubdivisionInfo *info = &s_statsLookups[controllerIndex].teamsData.teamSubdivisionInfos[i];
		if (info->teamID != teamID)
			continue;
		for (int j = 0; j < s_leagueCount; ++j)
		{
			bdLeagueSubdivisionResult *subdivision = &info->subdivisionInfo[j];
			int divisionID;
			int nameID;
			bool isSolo;
			if ((int)subdivision->m_leagueID != leagueID ||
			    !ParseMetaData(subdivision->m_metadata, subdivision->m_metadataLength, &divisionID, &nameID, &isSolo))
				continue;
			*subdivisionID = subdivision->m_subdivisionID;
			if (divisionID == 0)
				*inPlacement = true;
			return true;
		}
	}
	return false;
}

// 00697850  live/live_leagues.cpp:3430 (14035CF20)
bool League_FetchAllInfoForTeamInLeagueSuccess(TaskRecord *task)
{
	LeagueTeamSubdivisionInfo *info = static_cast<LeagueTeamSubdivisionInfo *>(task->payload);
	const LeagueTeamsData *teamsData = &s_statsLookups[task->controllerIndex].teamsData;
	info->lastUpdated = Sys_Milliseconds();
	unsigned long long subdivisionID;
	bool inPlacement;
	if (!League_FindTeamAndLeagueInFetchedData(task->controllerIndex, info->teamID, teamsData->currLeagueID, &subdivisionID,
	                                           &inPlacement))
		LUI_LeagueTeamInfoFetched(task->controllerIndex, info->teamID, false, false);
	else if (inPlacement)
		LUI_LeagueTeamInfoFetched(task->controllerIndex, info->teamID, true, true);
	else
		League_FetchLbDataByPivot(task->controllerIndex, info->teamID, subdivisionID, teamsData->numResultsToFetchForLeague);
	return true;
}

// 00694920  live/live_leagues.cpp:3728 (14035D4A0)
// The match's part is 0: the Store's function takes the server's third argument no more.
void League_RecordEvent(ControllerIndex_t controllerIndex, const char *event)
{
	StatsLookup *lookup = &s_statsLookups[controllerIndex];
	if (lookup->isPreSeason)
		return;
	char msgString[1024];
	int length = _snprintf(msgString, sizeof(msgString), "%d,%llu,%llu,%llu,%llu,%s,%lld", s_leagueVersion, 0ull,
	                       lookup->teamID, lookup->leagueID, lookup->subdivision.m_subdivisionID, event,
	                       lookup->stats.m_rating);
	for (int i = 0; i < 8; ++i)
		length += _snprintf(msgString + length, sizeof(msgString) - length, ",%d", lookup->stats.m_integers[i]);
	for (int i = 0; i < 3; ++i)
		length += _snprintf(msgString + length, sizeof(msgString) - length, ",%f", lookup->stats.m_floats[i]);
	++lookup->workCount;
	dwRecordEvent(controllerIndex, DW_EVENT_LEAGUE, 0, msgString, (int)strlen(msgString) + 1);
}

class bdLeague
{
public:
	RemoteTaskRef getTeamID(const unsigned long long *userIDs, unsigned int numUsers, bdGenericLeagueID *result);
	RemoteTaskRef getSubdivisionInfos(const unsigned long long *subdivisionIDs, bdLeagueSubdivisionInfo *results,
	                                  unsigned int numSubdivisions);
};
void *dwGetTwitchService(int controllerIndex);  // the lobby service
bdLeague *bdLobbyService_getLeague(void *service);  // name made up: bdLobbyService::getLeagues

extern const TaskDefinition task_leagueGetTeamID;
extern const TaskDefinition task_leagueFetchSoloTeamID;
extern const TaskDefinition task_leagueFetchHistorySubdivisionInfos;  // name made up
extern TeamLookup s_teamLookups[12];

bool League_FetchLeagueHistoryInternal(ControllerIndex_t controllerIndex, unsigned long long teamID, short leagueIndex);

struct tm
{
	int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
};
extern "C" long long _mktime64(tm *time);

// the online service's part for leagues (inlined)
static inline bdLeague *dwGetLeagueService(ControllerIndex_t controllerIndex)
{
	void *lobby = dwGetTwitchService(controllerIndex);
	return lobby ? bdLobbyService_getLeague(lobby) : nullptr;
}

// 00692820  live/live_leagues.cpp:443 (140354F30): "2012-11-13 08:00" as seconds since 1970, whatever the time zone here
int GetTokenTime(jsmntok_t *token)
{
	tm tval = {};
	tval.tm_mday = 2;
	tval.tm_year = 70;
	const int offset = (int)_mktime64(&tval) - 86400;
	tval = {};
	const char *string = GetTokenString(token);
	if (sscanf(string, "%04d-%02d-%02d %02d:%02d", &tval.tm_year, &tval.tm_mon, &tval.tm_mday, &tval.tm_hour,
	           &tval.tm_min) != 5)
	{
		va("could not parse date string (%s)", string);  // for DataError, which is gone
		return 0;
	}
	tval.tm_year -= 1900;
	tval.tm_mon -= 1;
	return (int)_mktime64(&tval) - offset;
}

// 00695950  live/live_leagues.cpp:1589 (1403583F0): true when the players' team is known already; else it is asked for,
// one team at a time, in place of the one that was looked up the longest ago
bool League_GetTeamID(ControllerIndex_t controllerIndex, const unsigned long long *members, int memberCount,
                      unsigned long long *result)
{
	bdLeague *league = dwGetLeagueService(controllerIndex);
	if (!league)
		return false;
	TeamLookup *oldest = nullptr;
	for (TeamLookup &lookup : s_teamLookups)
	{
		if (lookup.memberCount == memberCount && !memcmp(lookup.members, members, sizeof(members[0]) * memberCount))
		{
			lookup.lru = Sys_Milliseconds();
			if (!lookup.teamID.m_id)
				return false;
			*result = lookup.teamID.m_id;
			return true;
		}
		if (!oldest || lookup.lru < oldest->lru)
			oldest = &lookup;
	}
	if (TaskManager2_TaskIsInProgress(&task_leagueGetTeamID))
		return false;
	if (!oldest)
	{
		Com_Error(ERR_FATAL, "Ran out of league team lookup slots\n");
		return false;
	}
	oldest->lru = Sys_Milliseconds();
	oldest->memberCount = memberCount;
	memcpy(oldest->members, members, sizeof(members[0]) * memberCount);
	oldest->teamID.m_id = 0;
	++s_statsLookups[controllerIndex].workCount;
	RemoteTask *remoteTask = league->getTeamID(members, memberCount, &oldest->teamID).m_ptr;
	if (remoteTask)
	{
		TaskRecord *task = TaskManager2_CreateTask(&task_leagueGetTeamID, controllerIndex, nullptr, 0);
		task->payload = oldest;
		TaskRecord_SetRemoteTask(task, remoteTask);
		TaskManager2_StartTask(task);
	}
	return false;
}

// 00695FF0  live/live_leagues.cpp:2087 (inlined)
static inline bool League_FetchSoloTeamID(ControllerIndex_t controllerIndex)
{
	bdLeague *league = dwGetLeagueService(controllerIndex);
	if (!league)
		return false;
	LeagueTeamsData *teamsData = &s_statsLookups[controllerIndex].teamsData;
	RemoteTask *remoteTask = league->getTeamID(&teamsData->currPlayerXuid, 1, &teamsData->soloTeamID).m_ptr;
	TaskRecord *task = TaskManager2_CreateTask(&task_leagueFetchSoloTeamID, controllerIndex, nullptr, 0);
	task->payload = teamsData;
	TaskRecord_SetRemoteTask(task, remoteTask);
	TaskManager2_StartTask(task);
	teamsData->isUpdating = true;
	return true;
}

// 006960F0  live/live_leagues.cpp:2109 (140359330): a player's teams; for another player than the last one, the team of
// that player alone first
bool League_FetchTeamsList(ControllerIndex_t controllerIndex, int offset, int numResultsToFetch, unsigned long long xuid)
{
	if (numResultsToFetch > MAX_LEAGUE_TEAMS)
		numResultsToFetch = MAX_LEAGUE_TEAMS;
	LeagueTeamsData *teamsData = &s_statsLookups[controllerIndex].teamsData;
	teamsData->currTeamsListOffset = offset;
	teamsData->numResultsToFetch = numResultsToFetch;
	if (!xuid)
		xuid = s_winUserData[controllerIndex].xuid;
	if (!offset && teamsData->currPlayerXuid != xuid)
	{
		teamsData->currPlayerXuid = xuid;
		return League_FetchSoloTeamID(controllerIndex);
	}
	teamsData->currPlayerXuid = xuid;
	return League_FetchTeamsListInternal(controllerIndex, offset, numResultsToFetch);
}

// live/live_leagues.cpp (inlined): the names of all the divisions the team was in
static inline void League_FetchLeagueHistorySubdivisionInfos(ControllerIndex_t controllerIndex)
{
	bdLeague *league = dwGetLeagueService(controllerIndex);
	if (!league)
		return;
	unsigned long long subdivisionIDs[128];
	LeagueHistoryData *historyData = &s_statsLookups[controllerIndex].historyData;
	int count = 0;
	for (int i = 0; i < s_leagueCount; ++i)
	{
		const LeagueSeasonHistory *season = &historyData->leagueSeasonHistory[i];
		for (int j = 0; j < season->numResults; ++j)
			subdivisionIDs[count++] = season->history[j].subdivisionID;
	}
	RemoteTask *remoteTask = league->getSubdivisionInfos(subdivisionIDs, historyData->subdivisionInfos, count).m_ptr;
	if (!remoteTask)
		return;
	TaskRecord *task =
	    TaskManager2_CreateTask(&task_leagueFetchHistorySubdivisionInfos, controllerIndex, nullptr, 0);
	TaskRecord_SetRemoteTask(task, remoteTask);
	TaskManager2_StartTask(task);
}

// 00696910  live/live_leagues.cpp:2625 (14035B0B0): one league after another
bool League_FetchLeagueHistorySuccess(TaskRecord *task)
{
	const LeagueHistoryData *historyData = &s_statsLookups[task->controllerIndex].historyData;
	static_cast<LeagueSeasonHistory *>(task->payload)->numResults = bdRemoteTask_getNumResults(task->remoteTask);
	if (historyData->currLeagueIndex + 1 < s_leagueCount &&
	    League_FetchLeagueHistoryInternal(task->controllerIndex, historyData->currTeamID,
	                                      (short)(historyData->currLeagueIndex + 1)))
		return true;
	League_FetchLeagueHistorySubdivisionInfos(task->controllerIndex);
	return true;
}
#endif
