// live/live_sessions_dw.cpp, live/live_fileshare_search.cpp, live/live_storage_pub.cpp (Store builds): what is done when
// the online service has answered
#define T6_SOURCE "live/live_sessions_dw.cpp"
#ifdef T6_STORE

#include "client_mp/party.h"
#include "live/live_stats_store.h"
#include "live/live_user_store.h"
#include "universal/com_tasks_store.h"

extern PartyData_s g_lobbyData, g_partyData;

struct matchmakingInfo_t  // name made up; only what is used here is named
{
	unsigned char unknown0[0x17C];
	int m_recreateSession;
};
extern matchmakingInfo_t *g_matchmakingInfo;

struct SessionData  // only what is used here is named
{
	unsigned char staticData[0x10];
	bool sessionHandle;                // dyn starts here
	unsigned char sessionID[0x4E - 0x11];  // sessionInfo
	bool keysGenerated;
	bool sessionStartCalled;
};

struct createSessionTask_t  // name made up
{
	bool unknown0;
	bool inProgress;  // name made up
	SessionData *session;
};

bool IsServerRunning();
void bdSecurityInfo_toString(const unsigned char *id, char *str, unsigned int length);  // name made up
void Party_ReAddAllPlayers(PartyData_s *party);
void PartyHost_GamestateChanged(PartyData_s *party);  // the server's takes the reason too
void PartyHost_StartPartyComplete(ControllerIndex_t localControllerIndex, SessionData *session);
void LiveStorage_WritePlayerStats(ControllerIndex_t controllerIndex);

// 008D5380  live/live_sessions_dw.cpp:270 (140590120)
bool Session_CreateNonMatchmakingSessionSuccess(TaskRecord *task)
{
	const ControllerIndex_t localControllerIndex = task->controllerIndex;
	createSessionTask_t *createTask = static_cast<createSessionTask_t *>(task->payload);
	SessionData *session = createTask->session;
	createTask->inProgress = false;
	char idStr[24];
	bdSecurityInfo_toString(session->sessionID, idStr, 18);  // for a print, which is gone
	// LiveStorage_UploadStats, inlined
	if (Live_IsUserSignedInToDemonware(CONTROLLER_INDEX_0) && LiveStorage_StatsReadyToWrite(CONTROLLER_INDEX_0))
		LiveStorage_WritePlayerStats(CONTROLLER_INDEX_0);
	session->sessionHandle = true;
	session->keysGenerated = true;
	session->sessionStartCalled = false;
	if (!Com_SessionMode_IsMode(SESSIONMODE_ONLINE) &&
	    (IsServerRunning() ||
	     (!Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK) && !Com_SessionMode_IsMode(SESSIONMODE_OFFLINE))))
		return true;
	PartyHost_StartPartyComplete(localControllerIndex, session);
	return true;
}

// 008D5570  live/live_sessions_dw.cpp:506 (140590340)
bool Session_ModifySessionSuccess(TaskRecord *task)
{
	g_matchmakingInfo->m_recreateSession = 0;
	const SessionData *session = static_cast<const SessionData *>(task->payload);
	if (!Com_SessionMode_IsMode(SESSIONMODE_ONLINE))
		return true;
	if (session == g_lobbyData.session)
		Party_ReAddAllPlayers(&g_lobbyData);
	else if (session == g_partyData.session || session == g_partyData.presenceSession)
		Party_ReAddAllPlayers(&g_partyData);
	if (g_lobbyData.party_systemActive == 1 && g_lobbyData.areWeHost && g_lobbyData.inParty)  // Party_AreWeHost, inlined
		PartyHost_GamestateChanged(&g_lobbyData);
	return true;
}

// live/live_fileshare_search.cpp: a page of files found, and their statistics
struct bdStatsInfoEx
{
	void *vtable;
	unsigned int m_leaderboardID;
	int m_errorCode;
	unsigned long long m_entityID;
	const unsigned char *m_statsInfo;  // bdStatsInfo: the rating is at 0x20
};
static_assert(sizeof(bdStatsInfoEx) == 0x20, "bdStatsInfoEx");
struct bdFileID
{
	void *vtable;
	unsigned long long m_fileID;
};
struct fileshareSearch_t  // name made up; only what is used here is named
{
	bool dirty;
	unsigned char unknown1[0xC - 1];
	int category;
	unsigned char unknown10[0x5C4 - 0x10];
	ControllerIndex_t controllerIndex;
	bdFileID fileIDs[15];
	unsigned long long views[10];
	unsigned long long votes[10];
	int numFiles;
};
static_assert(__builtin_offsetof(fileshareSearch_t, fileIDs) == 0x5C8, "fileshareSearch_t");
static_assert(__builtin_offsetof(fileshareSearch_t, numFiles) == 0x758, "fileshareSearch_t");
extern fileshareSearch_t s_search;
extern bdStatsInfoEx s_ustatsInfo[20];
void Live_FileshareSearch_ReadVotes(ControllerIndex_t controllerIndex, int category);  // name made up

// 008D05D0  live/live_fileshare_search.cpp:413 (140582410): how often each was looked at; the votes are asked for next,
// unless something else is searched for by now
bool Live_FileshareSearch_ReadViewsSuccess(TaskRecord *)
{
	const unsigned int leaderboardID = 0xEE6CAEA0 + s_search.category;
	for (int i = 0; i < s_search.numFiles; ++i)
	{
		for (const bdStatsInfoEx &info : s_ustatsInfo)
		{
			if (info.m_entityID != s_search.fileIDs[i].m_fileID || info.m_leaderboardID != leaderboardID)
				continue;
			s_search.views[i] =
			    info.m_errorCode ? 0 : *reinterpret_cast<const unsigned long long *>(info.m_statsInfo + 0x20);
			break;  // the server's goes on: a later one would count
		}
	}
	if (!s_search.dirty && s_search.controllerIndex != (ControllerIndex_t)-1)
		Live_FileshareSearch_ReadVotes(s_search.controllerIndex, s_search.category);
	return true;
}

// live/live_storage_pub.cpp
extern "C" unsigned int store_143ED8224;  // sGameModeState
extern bool store_141EF8674;              // com_gamemodes.cpp's bInBackupState
extern bool s_playlistsFetched;           // names made up, these three: the server's s_completedOnlineWAD and
extern bool s_onlineWADFetched;           // s_onlineWADFileInfo.fetchCompleted are among them
extern bool s_completedOnlineWAD;
void Com_SessionMode_ResetModes();
void CL_Live_StopParty(bool keepPartyTogether);
void CL_Live_StopPrivateParty();
const char *Sys_GetExecutableName(const char *mode);  // name made up: "t6mp.exe" and so on
void Sys_QuitAndStartProcess(const char *exeName, const char *parameters);

// 008EB750  live/live_storage_pub.cpp:759 (1405AFC50): the Store's starts the game again
void LiveStorage_RefetchOnlineWAD()
{
	CL_Live_StopParty(false);
	CL_Live_StopPrivateParty();
	if (store_141EF8674)  // Com_GameMode_ResetModes, inlined
		Com_Error(ERR_FATAL, "\x15" "Com_GameMode_ResetModes: Can not reset the modes when in backup block!");
	store_143ED8224 = 0;
	Com_SessionMode_ResetModes();
	s_playlistsFetched = false;
	s_onlineWADFetched = false;
	s_completedOnlineWAD = false;
	Sys_QuitAndStartProcess(Sys_GetExecutableName("mp"), nullptr);
}

// live/live_win.cpp: how much can be sent in a second. bdBandwidthTestClient's functions, called with it (names made up).
struct bdBandwidthTestClient;
struct bdBandwidthTestResults;
extern bdBandwidthTestClient *g_bandwidthTestClient;
extern int s_uploadBitsPerSec;
void bdBandwidthTestClient_pump(bdBandwidthTestClient *client);
int bdBandwidthTestClient_getErrorCode(const bdBandwidthTestClient *client);
int bdBandwidthTestClient_getStatus(const bdBandwidthTestClient *client);
const bdBandwidthTestResults *bdBandwidthTestClient_getUploadResults(const bdBandwidthTestClient *client);
void bdBandwidthTestClient_stop(bdBandwidthTestClient *client);
void bdBandwidthTestClient_quit(bdBandwidthTestClient *client);
float bdBandwidthTestResults_getBandwidth(const bdBandwidthTestResults *results);  // in thousands of bits

enum LocalTaskState  // the enumerators' names made up
{
	LOCAL_TASK_INPROGRESS = 0,
	LOCAL_TASK_COMPLETE = 1,
	LOCAL_TASK_FAILED = 2,
};

// 008EEEF0  live/live_win.cpp:1924 (1405B5070)
LocalTaskState Live_RunBandwidthTest(TaskRecord *)
{
	enum { BD_BANDWIDTH_TEST_DONE = 7 };
	bdBandwidthTestClient_pump(g_bandwidthTestClient);
	if (bdBandwidthTestClient_getErrorCode(g_bandwidthTestClient))
	{
		bdBandwidthTestClient_stop(g_bandwidthTestClient);
		bdBandwidthTestClient_quit(g_bandwidthTestClient);
		s_uploadBitsPerSec = -1;
		return LOCAL_TASK_FAILED;
	}
	if (bdBandwidthTestClient_getStatus(g_bandwidthTestClient) != BD_BANDWIDTH_TEST_DONE)
		return LOCAL_TASK_INPROGRESS;
	s_uploadBitsPerSec = (int)(bdBandwidthTestResults_getBandwidth(
	                               bdBandwidthTestClient_getUploadResults(g_bandwidthTestClient)) * 1000.0f);
	bdBandwidthTestClient_stop(g_bandwidthTestClient);
	bdBandwidthTestClient_quit(g_bandwidthTestClient);
	return LOCAL_TASK_COMPLETE;
}
#endif
