// game/g_client_fields.cpp, Store build: what scripts set on a player as a field. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "game/g_client_fields.cpp"
#ifdef T6_STORE
#include "demo/demo.h"
#include "game/g_script_args_store.h"

struct client_fields_s;
void SV_SetAssignedTeam(ClientNum_t clientNum, int team);
void ClientUserinfoChanged(ClientNum_t clientNum);
void CalculateRanks();
void Demo_End(bool showEndDemoMenu);
bool Com_IsDedicatedServer();

enum
{
	TEAM_FFA_NONE = 0,
	TEAM_FFA_AXIS = 1,
	TEAM_FFA_ALLIES = 2,
	TEAM_FFA_THREE = 3,

	SESS_STATE_PLAYING = 0,
	SESS_STATE_DEAD = 1,
	SESS_STATE_SPECTATOR = 2,
	SESS_STATE_INTERMISSION = 3,

	// as g_scr_main_mp_more_store.cpp's
	CS_STATUS_ICONS = 0xA2A,
	MAX_STATUS_ICONS = 8,
	CS_HEAD_ICONS = 0xA32,
	MAX_HEAD_ICONS = 15,
};

// 005BEB50  game/g_client_fields.cpp:38 (14026A520)
void ClientScr_SetSessionTeam(gclient_t *pSelf, const client_fields_s *)
{
	pSelf->team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	if (pSelf - level.clients >= level.maxclients)
		SCR_ERROR("client is not pointing to the level.clients array");
	SV_SetAssignedTeam(static_cast<ClientNum_t>(pSelf->clientIndex), pSelf->team);
	ClientUserinfoChanged(static_cast<ClientNum_t>(pSelf - level.clients));
	CalculateRanks();
}

// 005BEC00  game/g_client_fields.cpp:57 (14026A5E0)
void ClientScr_SetFFATeam(gclient_t *pSelf, const client_fields_s *)
{
	const unsigned short team = static_cast<unsigned short>(Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0));
	if (team == scr_const.axis)
		pSelf->ffaTeam = TEAM_FFA_AXIS;
	else if (team == scr_const.allies)
		pSelf->ffaTeam = TEAM_FFA_ALLIES;
	else if (team == scr_const.team3)
		pSelf->ffaTeam = TEAM_FFA_THREE;
	else if (team == scr_const.none || team == scr_const.spectator)
		pSelf->ffaTeam = TEAM_FFA_NONE;
	else
		SCR_ERROR(va("'%s' is an illegal ffateam string. Must be allies or axis.", SL_ConvertToString(team)));
}

// 005BEEC0  game/g_client_fields.cpp:189 (14026A790)
void ClientScr_SetSessionState(gclient_t *pSelf, const client_fields_s *)
{
	const unsigned short state = static_cast<unsigned short>(Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0));
	if (state == scr_const.playing)
		pSelf->sessionState = SESS_STATE_PLAYING;
	else if (state == scr_const.dead)
		pSelf->sessionState = SESS_STATE_DEAD;
	else if (state == scr_const.spectator)
		pSelf->sessionState = SESS_STATE_SPECTATOR;
	else if (state == scr_const.intermission)
	{
		pSelf->ps.eFlags ^= 2;
		pSelf->sessionState = SESS_STATE_INTERMISSION;
		if (demo.state == DEMO_STATE_RECORDING && !Com_IsDedicatedServer() &&
		    pSelf->clientIndex == demo.header.defaultClient)
			Demo_End(false);
	}
	else
		SCR_ERROR(va("'%s' is an illegal sessionstate string. Must be playing, dead, spectator, or intermission.",
		             SL_ConvertToString(state)));
}

// 0061BFA0, 0061C140  game_mp/g_scr_main_mp.cpp:6430, :6499 (inlined): the icon's place among the configstrings from
// `first` on, counted from 1; 0 for "" or one that wasn't precached
static int GetIconIndex(const char *icon, int first, int count, const char *notPrecached)  // name made up
{
	if (!*icon)
		return 0;
	for (int i = 0; i < count; ++i)
	{
		char name[1024];
		SV_GetConfigstring(first + i, name, sizeof(name));
		if (!I_stricmp(name, icon))
			return i + 1;
	}
	SCR_ERROR(va(notPrecached, icon));
	return 0;
}

// 005BFFC0  game/g_client_fields.cpp:658 (14026B5E0)
void ClientScr_SetStatusIcon(gclient_t *pSelf, const client_fields_s *)
{
	pSelf->statusIcon = GetIconIndex(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), CS_STATUS_ICONS, MAX_STATUS_ICONS,
	                                 "Status icon '%s' was not precached\n");
}

// 005C00E0  game/g_client_fields.cpp:698 (14026B900)
void ClientScr_SetHeadIcon(gclient_t *pSelf, const client_fields_s *)
{
	gentity_t *ent = &g_entities[pSelf - level.clients];
	ent->s.iHeadIcon = static_cast<unsigned char>(GetIconIndex(Scr_GetString(SCRIPTINSTANCE_SERVER, 0), CS_HEAD_ICONS,
	                                                           MAX_HEAD_ICONS, "Head icon '%s' was not precached\n"));
}
#endif
