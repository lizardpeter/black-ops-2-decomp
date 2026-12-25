// lui/lui_cod_functions.cpp: the Engine functions of the LUI menus about the party and the lobby, the kind of match,
// playlists and leagues (Store builds; lui_cod_functions_store.cpp has the rest and says where the names are from)
#ifdef T6_STORE

#include "client_mp/party_local.h"
#include "live/live_stats_store.h"
#include "live/live_user_store.h"
#include "lui/lui_cod_functions_store.h"
#include "qcommon/com_gamemodes_store.h"
#include "ui/ui.h"
#include "ui/ui_playlists_store.h"

extern "C" unsigned int store_sessionModeFlags;  // com_sessionmodes.cpp
extern "C" bool store_141EF8675;                  // com_sessionmodes.cpp's bInBackupState
extern bool store_141EF8674;                      // com_gamemodes.cpp's bInBackupState
extern const dvar_t *party_maxplayers;
extern const dvar_t *party_maxlocalplayers;
extern const dvar_t *leaguePreSeasonForced;  // name made up
extern int s_partyProberSearchStartUTC;      // name made up: what PartyProber_GetSearchStartUTC returned

struct LeagueSeasonInfo  // name made up; only what is used here is named
{
	unsigned char unknown0[8];
	const char *name;
};

enum PlaylistLockState
{
	PLS_UNLOCKED = 0,
};
bool Playlist_RunRules(ControllerIndex_t controllerIndex, int playlistEntryNum);
PlaylistLockState Playlist_IsLocked(ControllerIndex_t controllerIndex, int playlistId);
int Playlist_GetCurrentId();
const char *Playlist_GetPlaylistName(ControllerIndex_t controllerIndex, int playlistId);
const char *Playlist_GetPlaylistDescription(ControllerIndex_t controllerIndex, int playlistId);
void Playlist_PushSuperCategoriesToLUI(lua_State *luaVM);
void Playlist_PushPlaylistsToLUI(int categoryId, lua_State *luaVM);
void Playlist_PushCategoriesToLUI(int superCategoryId, lua_State *luaVM);
int Party_GetDesiredMapPacks(int playlistId);  // name made up (1401C4B00)
// the Store's reads only the lobby's data, and its callers no longer pass which party
void Party_SendChangeTeamMsg(ControllerIndex_t controllerIndex, PartyData_s *party, bool next);
void PartyHost_ReassignTeams(PartyData_s *party);
const char *Party_GetStatus(PartyData_s *party, int *value);
void Com_SessionMode_ResetModes();
void Com_GametypeSettings_SetGametype(const char *gametype, bool loadDefaultSettings, bool force);
void League_PushLeagueStatsToLUI(lua_State *luaVM, ControllerIndex_t controllerIndex);
void League_PushTeamsListToLUI(lua_State *luaVM, ControllerIndex_t controllerIndex);
void League_PushTeamInfoToLUI(lua_State *luaVM, ControllerIndex_t controllerIndex, unsigned long long teamID);
void League_PushSeasonHistoryToLUI(lua_State *luaVM, ControllerIndex_t controllerIndex,
                                   unsigned long long teamID);  // name made up
bool League_FetchTeamSubdivisions(ControllerIndex_t controllerIndex, unsigned long long teamID, bool unknown);
bool League_FetchTeamsList(ControllerIndex_t controllerIndex, int leagueID, int offset, unsigned long long userID);
bool League_FetchAllInfoForTeam(ControllerIndex_t controllerIndex, unsigned long long teamID, int leagueID,
                                int seasonID);  // name made up
void League_SetTeamName(ControllerIndex_t controllerIndex, const char *teamName, int memberCount,
                        unsigned long long teamID);  // name made up
const char *UI_GetPlaylistLockedDescription(ControllerIndex_t controllerIndex, int playlistId,
                                            PlaylistLockState lockState);  // name made up (140401400)
extern const dvar_t *party_disableLockin;
bool League_FetchLbDataByRank(ControllerIndex_t controllerIndex, unsigned long long teamID,
                              unsigned long long subdivisionID, int offset, int count);
void UI_OpenMenu(LocalClientNum_t localClientNum, const char *menuName);  // here the Store calls it
int Live_GetMapIndex(const char *mapname);
int Live_CurrentFullPartyMapPackFlags(PartyData_s *party);
const char *League_GetSeasonDate(int seasonID);
const LeagueSeasonInfo *League_GetSeasonInfo(int seasonID);     // name made up
const LeagueSeasonInfo *League_GetActiveSeason(int seasonID);   // name made up
int Com_sprintf(char *dest, int size, const char *fmt, ...);
extern char s_localizedString[1024];  // name made up: LUI_CoD_MarkStringAsLocalized's

namespace LUI
{
// 1406B9A60  "PartyShowTeams"
luiReturnCount_e LUI_CoD_LuaCall_PartyShowTeams(lua_State *luaVM)
{
	enum { LOBBY_FLAG_TEAMS = 0x10 };  // name made up
	if (Party_InParty(&g_lobbyData) && Com_SessionMode_IsPublicOnlineGame() &&
	    !(g_lobbyData.lobbyFlags & LOBBY_FLAG_TEAMS))
		lua_pushboolean(luaVM, false);
	else
		lua_pushboolean(luaVM, true);
	return LUI_RETURN_1;
}

// 00519520  client_mp/party.cpp:7789 (inlined)
static inline bool Party_IsPostGameLobby(const PartyData_s *party)
{
	return party->restartMatchmakingTimer > 0 && (party->lobbyFlags & 0xFC) == 0x20;
}

// 1406B9AD0  "PartyIsPostGame"
luiReturnCount_e LUI_CoD_LuaCall_PartyIsPostGame(lua_State *luaVM)
{
	if (Party_InParty(&g_lobbyData) && Com_SessionMode_IsPublicOnlineGame())
		lua_pushboolean(luaVM, Party_IsPostGameLobby(&g_lobbyData));
	else
		lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}

// 1406B9B50  "PartyHostToggleStart"
luiReturnCount_e LUI_CoD_LuaCall_PartyHostToggleStart(lua_State *)
{
	if (Party_InParty(&g_lobbyData) && g_lobbyData.areWeHost)
		g_lobbyData.hostData.startToggled = !g_lobbyData.hostData.startToggled;
	return LUI_RETURN_0;
}

// 1406B9B80  "PartyHostIsReadyToStart"
luiReturnCount_e LUI_CoD_LuaCall_PartyHostIsReadyToStart(lua_State *luaVM)
{
	if (Party_InParty(&g_lobbyData) && g_lobbyData.areWeHost && g_lobbyData.hostData.startToggled)
		lua_pushboolean(luaVM, true);
	else
		lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}

// 1406B9EE0  "PartyGetHostUIState": of the lobby, else of the party
luiReturnCount_e LUI_CoD_LuaCall_PartyGetHostUIState(lua_State *luaVM)
{
	if (Party_InParty(&g_lobbyData))
		lua_pushnumber(luaVM, (float)g_lobbyData.hostData.uiState);
	else if (Party_InParty(&g_partyData))
		lua_pushnumber(luaVM, (float)g_partyData.hostData.uiState);
	else
		lua_pushnumber(luaVM, 0.0f);
	return LUI_RETURN_1;
}

// 1406B9F80  "PartyIsReadyToStart"
luiReturnCount_e LUI_CoD_LuaCall_PartyIsReadyToStart(lua_State *luaVM)
{
	if (Party_InParty(&g_lobbyData) && (g_lobbyData.lobbyFlags & 0xFC) == 0x10)
		lua_pushboolean(luaVM, true);
	else
		lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}

// 1406B9FE0  "PartyIsWaiting"
luiReturnCount_e LUI_CoD_LuaCall_PartyIsWaiting(lua_State *luaVM)
{
	if (Party_InParty(&g_lobbyData) && (g_lobbyData.lobbyFlags & 0xFC) == 4)
		lua_pushboolean(luaVM, true);
	else
		lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}

// 1406BA040  "PartyConnectingToDedicated", with Party_ConnectingToDedicated (00517000) inlined
luiReturnCount_e LUI_CoD_LuaCall_PartyConnectingToDedicated(lua_State *luaVM)
{
	lua_pushboolean(luaVM, g_lobbyData.inParty && g_lobbyData.currentHost.isDedicated);
	return LUI_RETURN_1;
}

// 1406BA2C0  "PartyHostFullyAwake": of the lobby we host, else of the party we host
luiReturnCount_e LUI_CoD_LuaCall_PartyHostFullyAwake(lua_State *luaVM)
{
	bool awake = false;
	if (Party_IsRunning(&g_lobbyData) && Party_AreWeHost(&g_lobbyData))
		awake = g_lobbyData.hostData.fullyAwake;
	else if (Party_IsRunning(&g_partyData) && Party_AreWeHost(&g_partyData))
		awake = g_partyData.hostData.fullyAwake;
	lua_pushboolean(luaVM, awake);
	return LUI_RETURN_1;
}

// 1406C7A30  "IsPartyLobbyRunning"
luiReturnCount_e LUI_CoD_LuaCall_IsPartyLobbyRunning(lua_State *luaVM)
{
	lua_pushboolean(luaVM, Party_IsRunning(&g_partyData));
	return LUI_RETURN_1;
}

// 1406C7A60  "IsGameLobbyRunning"
luiReturnCount_e LUI_CoD_LuaCall_IsGameLobbyRunning(lua_State *luaVM)
{
	lua_pushboolean(luaVM, Party_IsRunning(&g_lobbyData));
	return LUI_RETURN_1;
}

// 1406CF600  "IsJoiningAnotherParty"
luiReturnCount_e LUI_CoD_LuaCall_IsJoiningAnotherParty(lua_State *luaVM)
{
	lua_pushboolean(luaVM, g_partyData.joiningAnotherParty || g_lobbyData.joiningAnotherParty);
	return LUI_RETURN_1;
}

// 1406D3D10  "IsMatchMakingImpactedDueToParty": whether a member's connection is worse than an open one
luiReturnCount_e LUI_CoD_LuaCall_IsMatchMakingImpactedDueToParty(lua_State *luaVM)
{
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		if (g_partyData.partyMembers[i].status >= 3 && g_partyData.partyMembers[i].natType > 1)
		{
			lua_pushboolean(luaVM, true);
			return LUI_RETURN_1;
		}
	}
	lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}

// 1406B98D0  "LocalPlayerPartyNextTeam"
luiReturnCount_e LUI_CoD_LuaCall_LocalPlayerPartyNextTeam(lua_State *luaVM)
{
	Party_SendChangeTeamMsg(LUI_ToController(luaVM, 1), &g_lobbyData, true);
	return LUI_RETURN_0;
}

// 1406B98F0  "LocalPlayerPartyPrevTeam"
luiReturnCount_e LUI_CoD_LuaCall_LocalPlayerPartyPrevTeam(lua_State *luaVM)
{
	Party_SendChangeTeamMsg(LUI_ToController(luaVM, 1), &g_lobbyData, false);
	return LUI_RETURN_0;
}

// 1406BAA50  "PartyHostReassignTeams"
luiReturnCount_e LUI_CoD_LuaCall_PartyHostReassignTeams(lua_State *)
{
	if (Party_InParty(&g_lobbyData) && g_lobbyData.areWeHost)
		PartyHost_ReassignTeams(&g_lobbyData);
	return LUI_RETURN_0;
}

// 1406BA800  "PartyGetMemberCount", with GetPartyMemberCount inlined
luiReturnCount_e LUI_CoD_LuaCall_PartyGetMemberCount(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)(g_partyData.party_systemActive ? PartyClient_CountMembers(&g_partyData) : 0));
	return LUI_RETURN_1;
}

// 1406BA900  "PartySetMaxPlayerCount"
luiReturnCount_e LUI_CoD_LuaCall_PartySetMaxPlayerCount(lua_State *luaVM)
{
	if (Party_InParty(&g_lobbyData) || Party_InParty(&g_partyData))
		Dvar_SetIntFromSource(party_maxplayers, lua_tointeger(luaVM, 1), DVAR_SOURCE_INTERNAL);
	return LUI_RETURN_0;
}

// 1406BAA00  "PartySetMaxLocalPlayerCount"
luiReturnCount_e LUI_CoD_LuaCall_PartySetMaxLocalPlayerCount(lua_State *luaVM)
{
	if (Party_InParty(&g_lobbyData) || Party_InParty(&g_partyData))
		Dvar_SetIntFromSource(party_maxlocalplayers, lua_tointeger(luaVM, 1), DVAR_SOURCE_INTERNAL);
	return LUI_RETURN_0;
}

// client_mp/partyhost.cpp's PartyHost_SetUIState, for a party we host (inlined)
static inline void PartyHost_SetUIState(PartyData_s *party, int state)
{
	if (Party_InParty(party) && party->areWeHost)
	{
		party->hostData.uiState = state;
		PartyHost_GamestateChanged(party, "ui state changed");
	}
}

// 1406B9D10  "PartyHostSetUIState"
luiReturnCount_e LUI_CoD_LuaCall_PartyHostSetUIState(lua_State *luaVM)
{
	const int state = lua_tointeger(luaVM, 1);
	PartyHost_SetUIState(&g_lobbyData, state);
	PartyHost_SetUIState(&g_partyData, state);
	return LUI_RETURN_0;
}

// 1406B9D90  "PartyHostClearUIState"
luiReturnCount_e LUI_CoD_LuaCall_PartyHostClearUIState(lua_State *)
{
	PartyHost_SetUIState(&g_lobbyData, 0);
	PartyHost_SetUIState(&g_partyData, 0);
	return LUI_RETURN_0;
}

// 1406BA600  "PartyShowTruePlayerInfo": both ways the same
luiReturnCount_e LUI_CoD_LuaCall_PartyShowTruePlayerInfo(lua_State *luaVM)
{
	if (lua_tointeger(luaVM, 1) == -1)
	{
		lua_pushboolean(luaVM, true);
		return LUI_RETURN_1;
	}
	lua_pushboolean(luaVM, true);
	return LUI_RETURN_1;
}

// 1406D3DC0  "IsXuidPrivatePartyHost"
luiReturnCount_e LUI_CoD_LuaCall_IsXuidPrivatePartyHost(lua_State *luaVM)
{
	const unsigned long long xuid = LUI_ToXuid(luaVM, 1);
	lua_pushboolean(luaVM, g_partyData.inParty && Party_HostXuid(&g_partyData) == xuid);
	return LUI_RETURN_1;
}

// 1406B9860  "GetGameLobbyStatus"
luiReturnCount_e LUI_CoD_LuaCall_GetGameLobbyStatus(lua_State *luaVM)
{
	int value;
	lua_pushstring(luaVM, Party_GetStatus(&g_lobbyData, &value));
	lua_pushnumber(luaVM, (float)value);
	return LUI_RETURN_2;
}

// 1406BA340  "SearchTime": how many seconds the search for a match has lasted
luiReturnCount_e LUI_CoD_LuaCall_SearchTime(lua_State *luaVM)
{
	const int start = s_partyProberSearchStartUTC;
	if (!start)
		lua_pushnumber(luaVM, 0.0f);
	else
		lua_pushnumber(luaVM, (float)(LiveStorage_GetUTC() - start));
	return LUI_RETURN_1;
}

// 1406BB890  "SessionModeResetModes"
luiReturnCount_e LUI_CoD_LuaCall_SessionModeResetModes(lua_State *)
{
	Com_SessionMode_ResetModes();
	return LUI_RETURN_0;
}

// 1406BB8F0  "GameModeResetModes", with Com_GameMode_ResetModes inlined
luiReturnCount_e LUI_CoD_LuaCall_GameModeResetModes(lua_State *)
{
	if (store_141EF8674)
		Com_Error(ERR_FATAL, "\x15" "Com_GameMode_ResetModes: Can not reset the modes when in backup block!");
	store_143ED8224 = 0;
	return LUI_RETURN_0;
}

// 1406BB8A0  "SessionModeIsMode"
luiReturnCount_e LUI_CoD_LuaCall_SessionModeIsMode(lua_State *luaVM)
{
	lua_pushboolean(luaVM, (store_sessionModeFlags & (1u << (lua_tointeger(luaVM, 1) & 31))) != 0);
	return LUI_RETURN_1;
}

// 1406BB9A0  "GameModeIsMode"
luiReturnCount_e LUI_CoD_LuaCall_GameModeIsMode(lua_State *luaVM)
{
	lua_pushboolean(luaVM, (store_143ED8224 & (1u << (lua_tointeger(luaVM, 1) & 31))) != 0);
	return LUI_RETURN_1;
}

// com_sessionmodes.cpp (inlined): its message is the game modes'
static inline void Com_SessionMode_SetMode(eSessionModes mode, bool enable)
{
	if (store_141EF8675)
		Com_Error(ERR_FATAL, "\x15" "Com_GameMode_SetMode: Can not set the mode when in backup block!");
	if (enable)
		store_sessionModeFlags |= 1u << mode;
	else
		store_sessionModeFlags &= ~(1u << mode);
}

// 1406BB750  "SessionModeSetOnlineGame"
luiReturnCount_e LUI_CoD_LuaCall_SessionModeSetOnlineGame(lua_State *luaVM)
{
	Com_SessionMode_SetMode(SESSIONMODE_ONLINE, lua_toboolean(luaVM, 1) != 0);
	return LUI_RETURN_0;
}

// 1406BB7A0  "SessionModeSetSystemLink"
luiReturnCount_e LUI_CoD_LuaCall_SessionModeSetSystemLink(lua_State *luaVM)
{
	Com_SessionMode_SetMode(SESSIONMODE_SYSTEMLINK, lua_toboolean(luaVM, 1) != 0);
	return LUI_RETURN_0;
}

// 1406BB7F0  "SessionModeSetOffline"
luiReturnCount_e LUI_CoD_LuaCall_SessionModeSetOffline(lua_State *luaVM)
{
	Com_SessionMode_SetMode(SESSIONMODE_OFFLINE, lua_toboolean(luaVM, 1) != 0);
	return LUI_RETURN_0;
}

// 1406BB840  "SessionModeSetPrivate"
luiReturnCount_e LUI_CoD_LuaCall_SessionModeSetPrivate(lua_State *luaVM)
{
	Com_SessionMode_SetMode(SESSIONMODE_PRIVATE, lua_toboolean(luaVM, 1) != 0);
	return LUI_RETURN_0;
}

// 1406BB920  "GameModeSetMode" (mode, whether)
luiReturnCount_e LUI_CoD_LuaCall_GameModeSetMode(lua_State *luaVM)
{
	const bool enable = lua_toboolean(luaVM, 2) != 0;
	const int mode = lua_tointeger(luaVM, 1) & 31;
	if (store_141EF8674)
		Com_Error(ERR_FATAL, "\x15" "Com_GameMode_SetMode: Can not set the mode when in backup block!");
	if (enable)
		store_143ED8224 |= 1u << mode;
	else
		store_143ED8224 &= ~(1u << mode);
	return LUI_RETURN_0;
}

// 1406BD2C0  "SetGametype"
luiReturnCount_e LUI_CoD_LuaCall_SetGametype(lua_State *luaVM)
{
	Com_GametypeSettings_SetGametype(lua_tostring(luaVM, 1), true, false);
	return LUI_RETURN_0;
}

// 1406B7F90  "GetPlaylistID"
luiReturnCount_e LUI_CoD_LuaCall_GetPlaylistID(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)Playlist_GetCurrentId());
	return LUI_RETURN_1;
}

// 1406B7FD0  "SetPlaylistID"
luiReturnCount_e LUI_CoD_LuaCall_SetPlaylistID(lua_State *luaVM)
{
	s_currentPlaylistId = lua_tointeger(luaVM, 1);
	const ClientGameState &primary = clientGameStates[primaryLocalClient];
	Playlist_RunRules(primary.localClientNum == primaryLocalClient ? primary.controllerIndex : (ControllerIndex_t)-1, 0);
	return LUI_RETURN_0;
}

// 1406B7F40  "GetPlaylistSuperCategories"
luiReturnCount_e LUI_CoD_LuaCall_GetPlaylistSuperCategories(lua_State *luaVM)
{
	lua_createtable(luaVM, 0, 0);
	Playlist_PushSuperCategoriesToLUI(luaVM);
	return LUI_RETURN_1;
}

// 1406B7E40  "GetPlaylists" (category, all without)
luiReturnCount_e LUI_CoD_LuaCall_GetPlaylists(lua_State *luaVM)
{
	int categoryId = -1;
	if (lua_gettop(luaVM) > 0)
		categoryId = lua_tointeger(luaVM, 1);
	lua_createtable(luaVM, 0, 0);
	Playlist_PushPlaylistsToLUI(categoryId, luaVM);
	return LUI_RETURN_1;
}

// 1406B7EC0  "GetPlaylistCategories" (super category, all without)
luiReturnCount_e LUI_CoD_LuaCall_GetPlaylistCategories(lua_State *luaVM)
{
	int superCategoryId = -1;
	if (lua_gettop(luaVM) > 0)
		superCategoryId = lua_tointeger(luaVM, 1);
	lua_createtable(luaVM, 0, 0);
	Playlist_PushCategoriesToLUI(superCategoryId, luaVM);
	return LUI_RETURN_1;
}

// 1406B84A0  "IsPlaylistLocked" (controller, playlist)
luiReturnCount_e LUI_CoD_LuaCall_IsPlaylistLocked(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int playlistId = lua_tointeger(luaVM, 2);
	lua_pushboolean(luaVM, Playlist_IsLocked(controllerIndex, playlistId) != PLS_UNLOCKED);
	return LUI_RETURN_1;
}

// 1406B8030  "GetPlaylistName" (controller, playlist)
luiReturnCount_e LUI_CoD_LuaCall_GetPlaylistName(lua_State *luaVM)
{
	const int playlistId = lua_tointeger(luaVM, 2);
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	lua_pushstring(luaVM, Playlist_GetPlaylistName(controllerIndex, playlistId));
	return LUI_RETURN_1;
}

// 1406B81F0  "GetPlaylistDesc" (controller, playlist)
luiReturnCount_e LUI_CoD_LuaCall_GetPlaylistDesc(lua_State *luaVM)
{
	const int playlistId = lua_tointeger(luaVM, 2);
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	lua_pushstring(luaVM, Playlist_GetPlaylistDescription(controllerIndex, playlistId));
	return LUI_RETURN_1;
}

// 1406CF6E0  "GetDesiredContentMapPacks"
luiReturnCount_e LUI_CoD_LuaCall_GetDesiredContentMapPacks(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)Party_GetDesiredMapPacks(Playlist_GetCurrentId()));
	return LUI_RETURN_1;
}

// 1406B87D0  "GetLeagueStats"
luiReturnCount_e LUI_CoD_LuaCall_GetLeagueStats(lua_State *luaVM)
{
	League_PushLeagueStatsToLUI(luaVM, LUI_ToController(luaVM, 1));
	return LUI_RETURN_1;
}

// 1406B8FA0  "GetLeagueTeams"
luiReturnCount_e LUI_CoD_LuaCall_GetLeagueTeams(lua_State *luaVM)
{
	League_PushTeamsListToLUI(luaVM, LUI_ToController(luaVM, 1));
	return LUI_RETURN_1;
}

// 1406B8FD0  "FetchLeagueTeamSubdivisionInfos" (controller, team)
luiReturnCount_e LUI_CoD_LuaCall_FetchLeagueTeamSubdivisionInfos(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	League_FetchTeamSubdivisions(controllerIndex, LUI_ToXuid(luaVM, 2), false);
	return LUI_RETURN_0;
}

// 1406B8F20  "FetchLeagueTeams" (controller, league, offset, player)
luiReturnCount_e LUI_CoD_LuaCall_FetchLeagueTeams(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int leagueID = lua_tointeger(luaVM, 2);
	const int offset = lua_tointeger(luaVM, 3);
	League_FetchTeamsList(controllerIndex, leagueID, offset, LUI_ToXuid(luaVM, 4));
	return LUI_RETURN_0;
}

// 1406B92A0  "GetCachedLeagueTeamInfo" (controller, team)
luiReturnCount_e LUI_CoD_LuaCall_GetCachedLeagueTeamInfo(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	League_PushTeamInfoToLUI(luaVM, controllerIndex, LUI_ToXuid(luaVM, 2));
	return LUI_RETURN_1;
}

// 1406B9810  "GetLeagueSeasonHistory" (controller, team)
luiReturnCount_e LUI_CoD_LuaCall_GetLeagueSeasonHistory(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	League_PushSeasonHistoryToLUI(luaVM, controllerIndex, LUI_ToXuid(luaVM, 2));
	return LUI_RETURN_1;
}

// 1406B9230  "GetLeagueSeasonDate": \x15 and \x14 around a text say it needs no translation
luiReturnCount_e LUI_CoD_LuaCall_GetLeagueSeasonDate(lua_State *luaVM)
{
	Com_sprintf(s_localizedString, sizeof(s_localizedString), "\x15%s\x14", League_GetSeasonDate(lua_tointeger(luaVM, 1)));
	lua_pushstring(luaVM, s_localizedString);
	return LUI_RETURN_1;
}

// 1406B9550  "GetLeagueSeasonName", with League_GetSeasonName inlined
luiReturnCount_e LUI_CoD_LuaCall_GetLeagueSeasonName(lua_State *luaVM)
{
	const LeagueSeasonInfo *season = League_GetSeasonInfo(lua_tointeger(luaVM, 1));
	lua_pushstring(luaVM, season ? season->name : "");
	return LUI_RETURN_1;
}

// 1406B95C0  "LeagueIsPreSeason", with League_IsPreSeason inlined
luiReturnCount_e LUI_CoD_LuaCall_LeagueIsPreSeason(lua_State *luaVM)
{
	const int seasonID = lua_tointeger(luaVM, 1);
	lua_pushboolean(luaVM, Store_DvarGetBool(leaguePreSeasonForced) || !League_GetActiveSeason(seasonID));
	return LUI_RETURN_1;
}

// 1406B88F0  "SetLeagueTeamName" (controller, name, the team or none): says it leaves a value, though it leaves none
luiReturnCount_e LUI_CoD_LuaCall_SetLeagueTeamName(lua_State *luaVM)
{
	const int count = lua_gettop(luaVM);
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const char *teamName = lua_tostring(luaVM, 2);
	unsigned long long teamID = 0;
	if (count == 3)
		teamID = LUI_ToXuid(luaVM, 3);
	League_SetTeamName(controllerIndex, teamName, 2, teamID);
	return LUI_RETURN_1;
}

// 1406B8500  "GetLeagueLockedDescription" (controller, playlist)
luiReturnCount_e LUI_CoD_LuaCall_GetLeagueLockedDescription(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int playlistId = lua_tointeger(luaVM, 2);
	Com_sprintf(s_localizedString, sizeof(s_localizedString), "\x15%s\x14",
	            UI_GetPlaylistLockedDescription(controllerIndex, playlistId, Playlist_IsLocked(controllerIndex, playlistId)));
	lua_pushstring(luaVM, s_localizedString);
	return LUI_RETURN_1;
}

// 1406B9640  "FetchAllInfoForTeamInLeague" (controller, team, league, season)
luiReturnCount_e LUI_CoD_LuaCall_FetchAllInfoForTeamInLeague(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const unsigned long long teamID = LUI_ToXuid(luaVM, 2);
	const int leagueID = lua_tointeger(luaVM, 3);
	lua_pushboolean(luaVM, League_FetchAllInfoForTeam(controllerIndex, teamID, leagueID, lua_tointeger(luaVM, 4)));
	return LUI_RETURN_1;
}

// 1406B9910  "LocalPlayerIsCyclingTeams" (controller): whether the lobby's member is on the way to another team
luiReturnCount_e LUI_CoD_LuaCall_LocalPlayerIsCyclingTeams(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	bool cycling = false;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = g_lobbyData.partyMembers[i];
		if (member.status >= 2 && member.player == s_winUserData[controllerIndex].xuid)
		{
			cycling = member.teamInfo.switchTeam != member.teamInfo.team;
			break;
		}
	}
	lua_pushboolean(luaVM, cycling);
	return LUI_RETURN_1;
}

// 1406B99B0  "PartyLockedIn": the teams of a league match are fixed
luiReturnCount_e LUI_CoD_LuaCall_PartyLockedIn(lua_State *luaVM)
{
	if (Store_DvarGetBool(party_disableLockin))
	{
		lua_pushboolean(luaVM, false);
		return LUI_RETURN_1;
	}
	lua_pushboolean(luaVM, Party_InParty(&g_lobbyData) && Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH) &&
	                           (g_lobbyData.lobbyFlags & 0x10) != 0);
	return LUI_RETURN_1;
}

// client_mp/party.cpp's Party_GetPartyData (inlined): the lobby we are in, else the party
static inline PartyData_s *Party_GetPartyData()
{
	if (Party_InParty(&g_lobbyData))
		return &g_lobbyData;
	return Party_InParty(&g_partyData) ? &g_partyData : nullptr;
}

// 1406BA760  "PartyGetPlayerCount": of a lobby that isn't running too, once we are in it
luiReturnCount_e LUI_CoD_LuaCall_PartyGetPlayerCount(lua_State *luaVM)
{
	PartyData_s *party = Party_GetPartyData();
	if (!party && g_lobbyData.inParty)
		party = &g_lobbyData;
	lua_pushnumber(luaVM, (float)(party ? PartyClient_CountMembers(party) : 0));
	return LUI_RETURN_1;
}

// 1406BA850  "PartyGetMaxPlayerCount"
luiReturnCount_e LUI_CoD_LuaCall_PartyGetMaxPlayerCount(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)(Party_GetPartyData() ? Store_DvarGetInt(party_maxplayers) : 0));
	return LUI_RETURN_1;
}

// 1406BA950  "PartyGetMaxLocalPlayerCount"
luiReturnCount_e LUI_CoD_LuaCall_PartyGetMaxLocalPlayerCount(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)(Party_GetPartyData() ? Store_DvarGetInt(party_maxlocalplayers) : 0));
	return LUI_RETURN_1;
}

// 1406BAA80  "PartyGetTeamMemberCount" (team)
luiReturnCount_e LUI_CoD_LuaCall_PartyGetTeamMemberCount(lua_State *luaVM)
{
	PartyData_s *party = Party_GetPartyData();
	lua_pushnumber(luaVM, (float)(party ? PartyUI_CountTeamMembers(party, lua_tointeger(luaVM, 1)) : 0));
	return LUI_RETURN_1;
}

// ui/ui_playlists.cpp's small getters (inlined)
static inline bool Playlist_HavePlaylists()  // name made up: opens the waiting menu when they aren't here yet
{
	if (!s_havePlaylists && !Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK))
		UI_OpenMenu(primaryLocalClient, "popup_gettingdata");
	return s_havePlaylists;
}

static inline int Playlist_GetCategoryId(int playlistId)
{
	return playlists[playlistId].numEntries ? playlists[playlistId].category : -1;
}

// 1406B8280  "GetPlaylistIconName" (controller, playlist)
luiReturnCount_e LUI_CoD_LuaCall_GetPlaylistIconName(lua_State *luaVM)
{
	const int playlistId = lua_tointeger(luaVM, 2);
	lua_tointeger(luaVM, 1);
	lua_pushstring(luaVM, Playlist_HavePlaylists() ? playlists[playlistId].iconName : "");
	return LUI_RETURN_1;
}

// 1406B8340  "GetPlaylistCategoryFilter" (controller, playlist)
luiReturnCount_e LUI_CoD_LuaCall_GetPlaylistCategoryFilter(lua_State *luaVM)
{
	lua_tointeger(luaVM, 1);
	const int categoryId = Playlist_GetCategoryId(lua_tointeger(luaVM, 2));
	if (categoryId < 0)
		return LUI_RETURN_0;
	lua_pushstring(luaVM, Playlist_HavePlaylists() ? s_playlistCategories[categoryId].filterName : "");
	return LUI_RETURN_1;
}

// 1406B8410  "GetPlaylistSuperCategoryID" (playlist)
luiReturnCount_e LUI_CoD_LuaCall_GetPlaylistSuperCategoryID(lua_State *luaVM)
{
	const int categoryId = Playlist_GetCategoryId(lua_tointeger(luaVM, 1));
	if (categoryId < 0 || !s_playlistCategories[categoryId].numPlaylists)
		return LUI_RETURN_0;
	const int superCategoryId = s_playlistCategories[categoryId].superCategory;
	if (superCategoryId < 0)
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, (float)superCategoryId);
	return LUI_RETURN_1;
}

// 1406B8B20  "FetchLeagueLbData" (controller, subdivision, offset, team or none, count or none)
luiReturnCount_e LUI_CoD_LuaCall_FetchLeagueLbData(lua_State *luaVM)
{
	unsigned long long teamID = 0;
	int count = 0;
	if (lua_gettop(luaVM) == 4)
		teamID = LUI_ToXuid(luaVM, 4);
	if (lua_gettop(luaVM) > 4)
		count = lua_tointeger(luaVM, 5);
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const unsigned long long subdivisionID = LUI_ToXuid(luaVM, 2);
	const int offset = lua_tointeger(luaVM, 3);
	League_FetchLbDataByRank(controllerIndex, teamID, subdivisionID, offset, count);
	return LUI_RETURN_1;
}

// client_mp/partyhost.cpp's PartyHost_SetUIEvent, for a party we host (inlined)
static inline void PartyHost_SetUIEvent(PartyData_s *party, int event)
{
	if (Party_InParty(party) && party->areWeHost)
	{
		party->hostData.uiEvent = event;
		party->hostData.uiEventTime = Sys_Milliseconds();
		PartyHost_GamestateChanged(party, "ui event changed");
	}
}

// 1406B9E00  "PartyHostSetUIEvent"
luiReturnCount_e LUI_CoD_LuaCall_PartyHostSetUIEvent(lua_State *luaVM)
{
	const int event = lua_tointeger(luaVM, 1);
	PartyHost_SetUIEvent(&g_lobbyData, event);
	PartyHost_SetUIEvent(&g_partyData, event);
	return LUI_RETURN_0;
}

// 1406BADF0  "DoesPartyHaveDLCForMap" (map): true for a map that isn't known
luiReturnCount_e LUI_CoD_LuaCall_DoesPartyHaveDLCForMap(lua_State *luaVM)
{
	const int mapIndex = Live_GetMapIndex(lua_tostring(luaVM, 1));
	if (mapIndex < 0)
	{
		lua_pushboolean(luaVM, true);
		return LUI_RETURN_1;
	}
	const unsigned int mapSource = s_liveMaps[mapIndex].mapSource;
	PartyData_s *party = Party_InParty(&g_lobbyData) && !Com_SessionMode_IsPublicOnlineGame() ? &g_lobbyData : &g_partyData;
	lua_pushboolean(luaVM, (mapSource & Live_CurrentFullPartyMapPackFlags(party)) != 0);
	return LUI_RETURN_1;
}

// 1406CF6C0  "GetMinimumContentMapPacks" ("GetInstallStatus" is the same code)
luiReturnCount_e LUI_CoD_LuaCall_GetMinimumContentMapPacks(lua_State *luaVM)
{
	lua_pushnumber(luaVM, 2.0f);
	return LUI_RETURN_1;
}

// 1406BFA50  "CanPauseZombiesGame", and 14 more whose answer is always no
luiReturnCount_e LUI_CoD_LuaCall_CanPauseZombiesGame(lua_State *luaVM)
{
	lua_pushboolean(luaVM, false);
	return LUI_RETURN_1;
}
}
#endif
