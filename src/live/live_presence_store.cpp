// live/live_presence_win.cpp, live/live_anticheat.cpp (Store builds): what the player's friends see them doing, and the
// features an account may not use
#define T6_SOURCE "live/live_presence_win.cpp"
#ifdef T6_STORE

#include <stdlib.h>

#include "live/live_stats_store.h"
#include "qcommon/com_gamemodes_store.h"
#include "ui/ui_playlists_store.h"
#include "universal/q_shared.h"

struct presenceData_t  // name made up; one a controller
{
	int unknown0;
	unsigned char presence;
	unsigned char unknown5[0x14 - 5];
};
static_assert(sizeof(presenceData_t) == 0x14, "presenceData_t");
enum
{
	PRESENCE_LOBBY = 3,  // names made up
	PRESENCE_THEATER = 7,
	RICH_PRESENCE_LOBBY = 7,
	RICH_PRESENCE_THEATER = 8,
};
extern const dvar_t *xblive_loggedin;
extern presenceData_t s_controllerPresence[];  // name made up
extern int s_presence;                         // name made up: s_presenceData.presence
extern bool s_presenceChanged;                 // name made up
void Live_SetRichPresence(int state);          // name made up (14034EEE0): a row of its table of texts

// 008D29B0  live/live_presence_win.cpp:384 (14058BDE0)
void Live_SetLobbyPresence(ControllerIndex_t controllerIndex)
{
	if (!Store_DvarGetBool(xblive_loggedin))
		return;
	const bool isTheater = Com_GameMode_IsMode(GAMEMODE_THEATER);
	const int presence = isTheater ? PRESENCE_THEATER : PRESENCE_LOBBY;
	s_presence = presence;
	if (s_controllerPresence[controllerIndex].presence != presence)
	{
		s_controllerPresence[controllerIndex].presence = (unsigned char)presence;
		s_presenceChanged = true;
	}
	Live_SetRichPresence(isTheater ? RICH_PRESENCE_THEATER : RICH_PRESENCE_LOBBY);
}

// 008D2CC0  live/live_presence_win.cpp:541 (14058C180): the table ends with an empty name
int Live_GetMapIndex(const char *mapname)
{
	int i = 0;
	do
	{
		if (I_strcmp(mapname, s_liveMaps[i].name) == 0)
			return i;
		++i;
	} while (*s_liveMaps[i].name);
	return -1;
}

struct featureBan_t  // name made up
{
	long long feature;
	unsigned int expires;  // in UTC
	unsigned char unknownC[0x18 - 0xC];
};
static_assert(sizeof(featureBan_t) == 0x18, "featureBan_t");
enum { MAX_FEATURE_BANS = 14 };
extern featureBan_t s_featureBans[MAX_LOCAL_CLIENTS][MAX_FEATURE_BANS];  // name made up

// 140577430, the console's LiveAntiCheat_FeatureIsBanned: the first ban of each controller is the one that counts
bool Store_IsUserPenalized(int feature)
{
	for (int controller = 0; controller < MAX_LOCAL_CLIENTS; ++controller)
	{
		for (int i = 0; i < MAX_FEATURE_BANS; ++i)
		{
			if (s_featureBans[controller][i].feature == feature)
			{
				if (s_featureBans[controller][i].expires >= (unsigned int)_time64(nullptr))
					return true;
				break;
			}
		}
	}
	return false;
}

struct LanChallengeResponse  // name made up
{
	unsigned long long response;
	int time;
	unsigned long long unknown10;
};
static_assert(sizeof(LanChallengeResponse) == 0x18, "LanChallengeResponse");
extern LanChallengeResponse s_lanChallengeResponses[];
extern const dvar_t *lanChallengeResponse;
int Sys_Milliseconds();

// 140577C00, not in the server: only in a match over the local network
void Store_SetLanChallengeResponse(int clientNum, unsigned long long response)
{
	if (!Store_DvarGetBool(lanChallengeResponse) || !Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK))
		return;
	LanChallengeResponse *entry = &s_lanChallengeResponses[clientNum];
	entry->response = response;
	entry->time = Sys_Milliseconds();
	entry->unknown10 = 0;
}

extern const dvar_t *allowAllNAT;
extern int s_natType;                 // name made up
extern bool s_udpPortOpen;            // name made up: the server's thread clears it when its port can't be had
extern int s_uploadBitsPerSec;
int Live_GetNecessaryBandwidth(int playerCount);
enum { NAT_STRICT = 3 };  // name made up
enum
{
	CANT_HOST_NAT = 4,  // names made up
	CANT_HOST_PORT = 5,
	CANT_HOST_BANDWIDTH = 7,
};

// 1405B4FA0, the server's (008C9E50, live/live.cpp:1739) with the reason
bool Live_CanHostServer(ControllerIndex_t, int playerCount, int *failureReason)
{
	const int natType = s_natType;
	if (!Store_DvarGetBool(allowAllNAT) && natType == NAT_STRICT)
	{
		*failureReason = CANT_HOST_NAT;
		return false;
	}
	if (!s_udpPortOpen)
	{
		*failureReason = CANT_HOST_PORT;
		return false;
	}
	if (s_uploadBitsPerSec == -1)
		return true;
	if (s_uploadBitsPerSec >= Live_GetNecessaryBandwidth(playerCount))
		return true;
	*failureReason = CANT_HOST_BANDWIDTH;
	return false;
}
#endif
