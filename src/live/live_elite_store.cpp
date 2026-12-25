// live/live_elite.cpp (Store builds): the clan of Call of Duty Elite a player is in, as the service's answers come in.
// The server's prints and asserts are gone.
#define T6_SOURCE "live/live_elite.cpp"
#ifdef T6_STORE

#include <stdlib.h>

#include "live/live_storage_store.h"
#include "universal/com_tasks_store.h"

bool Com_IsDedicatedServer();
void FriendsUnified_UpdateList(ControllerIndex_t controllerIndex);
unsigned int bdRemoteTask_getNumResults(const RemoteTask *task);

extern const dvar_t *disableAllTheEliteThings;
extern const dvar_t *enableJapaneseElite;
extern const dvar_t *loc_language;

enum { LANGUAGE_JAPANESE = 11, LANGUAGE_FULLJAPANESE = 13 };

class bdTeamMember
{
public:
	bdTeamMember();
	~bdTeamMember();
	bdTeamMember &operator=(const bdTeamMember &) = default;

	void *vtable;
	unsigned char unknown8[8];
	unsigned long long m_userID;
	unsigned char unknown18[0x60 - 0x18];
};
static_assert(sizeof(bdTeamMember) == 0x60, "bdTeamMember");

struct clanXPPayload  // name made up: the end of the answer to the request for the clan's level
{
	unsigned char unknown0[0x20];
	int clanXP;
	unsigned char unknown24[0x38 - 0x24];
	int clanLevel;
};

enum eliteClanStatus
{
	ELITECLAN_GET_PUBLIC_PROFILE = 14,
	ELITECLAN_GET_PRIVATE_PROFILE = 16,
	ELITECLAN_GET_CLAN_LEVELANDXP = 20,
	ELITECLAN_SUCCEEDED = 23,
};

struct eliteClanData_t  // only what is used here is named
{
	unsigned char teamInfos[0x60];
	int numTotalTeams;
	bdTeamMember *teamMembers() { return reinterpret_cast<bdTeamMember *>(teamMembersData); }
	alignas(8) unsigned char teamMembersData[100 * 0x60];  // bdTeamMember[100]
	int numTotalTeamMembers;
	unsigned char unknown25F0[0x6630 - 0x25EC];
	int numTotalTeamPublicProfiles;
	unsigned char unknown6638[0x66B4 - 0x6634];
	int mClanXP;
	int mClanLevel;
};
static_assert(__builtin_offsetof(eliteClanData_t, numTotalTeamMembers) == 0x25E8, "eliteClanData_t");
static_assert(__builtin_offsetof(eliteClanData_t, numTotalTeamPublicProfiles) == 0x6630, "eliteClanData_t");
static_assert(__builtin_offsetof(eliteClanData_t, mClanXP) == 0x66B4, "eliteClanData_t");

struct eliteUser_t  // name made up
{
	eliteClanData_t eliteClanData;
	unsigned char unknown66C0[0x66E8 - 0x66C0];
	unsigned long long xuid;
	unsigned int progress;  // a bit for each status that was reached
	eliteClanStatus status;
	int retryCount;
	int nextRetryTime;
};
static_assert(sizeof(eliteUser_t) == 0x6700, "eliteUser_t");
static_assert(__builtin_offsetof(eliteUser_t, xuid) == 0x66E8, "eliteUser_t.xuid");
extern eliteUser_t s_elite[1];

enum EliteStats_e  // names made up, but the first two
{
	ELITE_STAT_COUNT = 3,
};
extern const char *s_eliteStatNames[ELITE_STAT_COUNT];  // name made up: "isMember", ..

// What the server's setter of an elite user's status does at each use
static inline void LiveElite_SetStatus(ControllerIndex_t controllerIndex, eliteClanStatus status)
{
	eliteUser_t *elite = &s_elite[controllerIndex];
	elite->progress |= 1u << status;
	elite->status = status;
	elite->retryCount = 0;
}

// 14057A470, not in the server: whether one of the player's Elite stats is set
bool LiveElite_GetStatValue(ControllerIndex_t controllerIndex, EliteStats_e stat)
{
	if (!controllerNetworkData[controllerIndex].playerStats.statsFetched || (unsigned int)stat >= ELITE_STAT_COUNT)
		return false;
	ddlState_t searchState;
	if (!DDL_MoveTo(&s_playerStatsRootState, &searchState, 2, "eliteStats", s_eliteStatNames[stat]))
		return false;
	unsigned char *buffer = Store_GetStatsBuffer(controllerIndex, 
	                                             "d:\\workspace\\outrun\\t6\\pc\\dev\\code\\src\\live\\live_elite.cpp",
	                                             "LiveElite_GetStatValue", 0x1CF, STATS_LOCATION_NORMAL);
	return (int)DDL_GetUInt(&searchState, buffer) > 0;
}

// 008CCCD0  live/live_elite.cpp:1258 (14057A790): the player is taken out of the list of their clan's members, and
// the last one takes the place. A player who isn't in it still costs the last one
bool LiveElite_GetMembersSuccess(TaskRecord *task)
{
	bdTeamMember memberSwap;
	if (!task)
		return false;
	eliteClanData_t *eliteCD = &s_elite[task->controllerIndex].eliteClanData;
	eliteCD->numTotalTeamMembers = bdRemoteTask_getNumResults(task->nestedTask->remoteTask);
	const eliteUser_t *elite = &s_elite[task->controllerIndex];
	LiveElite_SetStatus(task->controllerIndex, ELITECLAN_GET_CLAN_LEVELANDXP);
	for (int i = 0; i < eliteCD->numTotalTeamMembers - 1; ++i)
	{
		if (elite->xuid == eliteCD->teamMembers()[i].m_userID)
		{
			eliteCD->teamMembers()[i] = eliteCD->teamMembers()[eliteCD->numTotalTeamMembers - 1];
			break;
		}
	}
	--eliteCD->numTotalTeamMembers;
	if (eliteCD->numTotalTeamMembers > 0)
		FriendsUnified_UpdateList(task->controllerIndex);
	return true;
}

// 008CBEF0  live/live_elite.cpp:1377 (14057A990)
bool LiveElite_GetClanXPAndLevelSuccess(TaskRecord *task)
{
	bdTeamMember memberSwap;
	if (!task || !task->payload)
		return false;
	const clanXPPayload *payload = static_cast<const clanXPPayload *>(task->payload);
	eliteClanData_t *eliteCD = &s_elite[task->controllerIndex].eliteClanData;
	eliteCD->mClanXP = payload->clanXP;
	eliteCD->mClanLevel = payload->clanLevel;
	LiveElite_SetStatus(task->controllerIndex, ELITECLAN_SUCCEEDED);
	return true;
}

// 008CCE70  live/live_elite.cpp:1475 (14057AAD0): nothing more to ask for a player in no clan
bool LiveElite_GetMembershipSuccess(TaskRecord *task)
{
	if (!task)
		return false;
	eliteClanData_t *eliteCD = &s_elite[task->controllerIndex].eliteClanData;
	eliteCD->numTotalTeams = bdRemoteTask_getNumResults(task->nestedTask->remoteTask);
	LiveElite_SetStatus(task->controllerIndex,
	                    eliteCD->numTotalTeams > 0 ? ELITECLAN_GET_PUBLIC_PROFILE : ELITECLAN_SUCCEEDED);
	return true;
}

// 008CCF50  live/live_elite.cpp:1573 (14057AC20)
bool LiveElite_GetTeamPublicProfileSuccess(TaskRecord *task)
{
	if (!task)
		return false;
	s_elite[task->controllerIndex].eliteClanData.numTotalTeamPublicProfiles =
	    bdRemoteTask_getNumResults(task->nestedTask->remoteTask);
	LiveElite_SetStatus(task->controllerIndex, ELITECLAN_GET_PRIVATE_PROFILE);
	return true;
}

// 14057B330, not in the server
bool LiveElite_IsAvailable()
{
	if (Com_IsDedicatedServer() || Store_DvarGetBool(disableAllTheEliteThings))
		return false;
	const int language = Store_DvarGetInt(loc_language);
	if (language == LANGUAGE_JAPANESE || language == LANGUAGE_FULLJAPANESE)
		return Store_DvarGetBool(enableJapaneseElite);
	return true;
}

const dvar_t *_Dvar_RegisterBool(const char *dvarName, bool value, unsigned int flags, const char *description);
void LiveElite_Clear(ControllerIndex_t controllerIndex);

// 008CD8D0  live/live_elite.cpp:3426 (14057B030)
void LiveElite_Init()
{
	enum { DVAR_CONFIGURABLE = 0x20000 };  // name made up
	LiveElite_Clear(CONTROLLER_INDEX_0);
	disableAllTheEliteThings = _Dvar_RegisterBool("disableAllTheEliteThings", true, DVAR_CONFIGURABLE, "");
	_Dvar_RegisterBool("enableUCDErrorRecording", false, DVAR_CONFIGURABLE, "");
	_Dvar_RegisterBool("enableERegErrorRecording", true, DVAR_CONFIGURABLE, "");
	enableJapaneseElite = _Dvar_RegisterBool("enableJapaneseElite", true, DVAR_CONFIGURABLE, "");
	_Dvar_RegisterBool("tu6_marketingOptIn", true, DVAR_CONFIGURABLE, "");
}
#endif
