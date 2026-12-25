// live/live_leagues.cpp: the player's teams, leagues, divisions and their statistics (Store builds). Layouts: the server
// PDB's; a subdivision's metadata is 0x1000 bytes in the Store, 64 on the server.
#pragma once
#ifdef T6_STORE

#include "live/live_storage_store.h"

enum StatsState
{
	STATS_STATE_ERROR = 0,
	STATS_STATE_READY_TO_FETCH = 1,
	STATS_STATE_FETCHING_SUBDIVISION = 2,
	STATS_STATE_FETCHED_SUBDIVISION = 3,
	STATS_STATE_FETCHING_STATS = 4,
	STATS_STATE_FETCHED = 5,
	STATS_STATE_HAVE_OUTCOMES = 6,
	STATS_STATE_DIRTY = 7,
	STATS_STATE_DIRTY_UPLOADING_STATS = 8,
	STATS_STATE_DIRTY_NEED_SUBDIVISION = 9,
	STATS_STATE_DIRTY_REFETCHING_SUBDIVISION = 10,
};

struct bdLeagueSubdivisionResult
{
	void *vtable;
	unsigned long long m_teamID;
	unsigned long long m_leagueID;
	unsigned long long m_subdivisionID;
	unsigned char m_metadata[0x1000];
	unsigned int m_metadataLength;
};
static_assert(sizeof(bdLeagueSubdivisionResult) == 0x1028, "bdLeagueSubdivisionResult");

struct bdLeagueStatsInfo
{
	void *vtable;
	unsigned long long m_teamID;
	unsigned long long m_subdivisionID;
	unsigned char m_writeType;
	long long m_rating;
	int m_integers[8];
	float m_floats[3];
	unsigned int m_rank;
	unsigned int m_secondsSinceUpdate;
	char m_name[65];
};
static_assert(sizeof(bdLeagueStatsInfo) == 0xA0, "bdLeagueStatsInfo");

struct LeagueStats
{
	int rankPoints;
	int rank;
	float floats[3];
	int ints[8];
};
static_assert(sizeof(LeagueStats) == 0x34, "LeagueStats");

enum { MAX_LEAGUE_TEAMS = 12, MAX_TEAM_SUBDIVISIONS = 8 };

struct LeagueTeamSubdivisionInfo
{
	unsigned long long teamID;
	bdLeagueSubdivisionResult subdivisionInfo[MAX_TEAM_SUBDIVISIONS];
	bool isSolo;
	int lastUpdated;
};
static_assert(sizeof(LeagueTeamSubdivisionInfo) == 0x8150, "LeagueTeamSubdivisionInfo");

struct bdGenericLeagueID
{
	void *vtable;
	unsigned long long m_id;
};

struct LeagueTeamsData
{
	bool isUpdating;
	int numResults;
	int numResultsToFetch;
	int currLeagueID;
	int currTeamsListOffset;
	int numResultsToFetchForLeague;
	unsigned char teams[MAX_LEAGUE_TEAMS][0x460];  // bdLeagueUserTeamResult
	LeagueTeamSubdivisionInfo teamSubdivisionInfos[MAX_LEAGUE_TEAMS];
	unsigned char unknown64458[0x6B0B8 - 0x64458];  // teamMemberInfos, teamInfos
	bdGenericLeagueID soloTeamID;
	unsigned long long currPlayerXuid;
};
static_assert(sizeof(LeagueTeamsData) == 0x6B0D0, "LeagueTeamsData");
static_assert(__builtin_offsetof(LeagueTeamsData, teamSubdivisionInfos) == 0x3498, "LeagueTeamsData");

struct LeagueLbData
{
	bool isUpdating;
	int numResults;
	int totalResults;
	int offset;
	unsigned long long currTeamID;
	unsigned long long currSubdivisionID;
	unsigned long long pivotEntity;
	unsigned char unknown28[0x13D50 - 0x28];  // lbRows, teamMemberInfo
	int lastUpdated;
};
static_assert(__builtin_offsetof(LeagueLbData, lastUpdated) == 0x13D50, "LeagueLbData");

struct bdLeagueTeamHistory  // name made up; only what is used here is named
{
	unsigned char unknown0[0x10];
	unsigned long long subdivisionID;
};
struct LeagueSeasonHistory
{
	bdLeagueTeamHistory history[16];
	int numResults;
};
static_assert(sizeof(LeagueSeasonHistory) == 0x188, "LeagueSeasonHistory");
struct bdLeagueSubdivisionInfo
{
	unsigned char unknown0[0x1030];
};
struct LeagueHistoryData
{
	LeagueSeasonHistory leagueSeasonHistory[8];
	bdLeagueSubdivisionInfo subdivisionInfos[128];
	int numSubdivisionInfos;
	unsigned long long currTeamID;
	short currLeagueIndex;
	int lastUpdated;
};
static_assert(__builtin_offsetof(LeagueHistoryData, currTeamID) == 0x82448, "LeagueHistoryData");

struct TeamLookup  // the team of up to 6 players
{
	int memberCount;
	int lru;
	unsigned long long members[6];
	bdGenericLeagueID teamID;
};
static_assert(sizeof(TeamLookup) == 0x48, "TeamLookup");

struct StatsLookup  // one a controller
{
	StatsState state;
	int workCount;
	int workTime;
	int backoffCount;
	unsigned long long leagueID;
	int divisionID;
	bool isSolo;
	int nameID;
	unsigned long long teamID;
	int memberCount;
	char teamName[65];
	bool isPreSeason;
	bdLeagueSubdivisionResult subdivision;
	bdLeagueStatsInfo stats;
	LeagueTeamsData teamsData;
	unsigned char unknown6C210[8];
	LeagueHistoryData historyData;
	unsigned char unknownEE670[0xEE720 - 0xEE670];  // .. matchOutcome
	unsigned long long previousSubdivisionID;
	int previousDivisionID;
	bool refreshRequested;
};
static_assert(sizeof(StatsLookup) == 0xEE730, "StatsLookup");
static_assert(__builtin_offsetof(StatsLookup, subdivision) == 0x78, "StatsLookup.subdivision");
static_assert(__builtin_offsetof(StatsLookup, stats) == 0x10A0, "StatsLookup.stats");
static_assert(__builtin_offsetof(StatsLookup, teamsData) == 0x1140, "StatsLookup.teamsData");

extern StatsLookup s_statsLookups[1];
extern int s_leagueCount;

enum jsmntype_t
{
	JSMN_PRIMITIVE = 0,
	JSMN_OBJECT = 1,
	JSMN_ARRAY = 2,
	JSMN_KEY = 3,
	JSMN_STRING = 4,
};

struct jsmntok_t
{
	jsmntype_t type;
	int start;
	int end;
	int size;  // how many tokens are inside
	void *val;
	int primType;
};
static_assert(sizeof(jsmntok_t) == 0x20, "jsmntok_t");
#endif
