// client_mp/party.cpp (CoDMPServer_PC: party.obj), the Store build's functions: a party member's side of the lobby.
// The handlers' names come from the table of messages at 1408E7330 (text, function), whose texts are the server's.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/party.cpp"

#include <stdlib.h>
#include <string.h>

#include "client_mp/party_local.h"
#include "t6_static.h"

extern "C" void StoreSetControllerInUse(ControllerIndex_t controller, bool inUse);  // Com_LocalClient_SetBeingUsed
extern int com_errorEntered;
extern const dvar_t *tu2_partyCheckRulesOnSetup;
extern const dvar_t *ui_mapname;
extern const dvar_t *ui_gametype;
extern const dvar_t *party_mapname;
void Dvar_SetString(const dvar_t *dvar, const char *value);
bool Playlist_RunRules(ControllerIndex_t controllerIndex, int playlistEntryNum);
const char *UI_GetMapDisplayName(const char *mapName);
void UI_OpenMenu(LocalClientNum_t localClientNum, const char *menuName);
void UI_CloseMenu(LocalClientNum_t localClientNum, const char *menuName);
bool LiveStats_Probation_CheckForProbation(ControllerIndex_t controllerIndex, eGameModes mode, bool showMessage);
void Party_SetVoiceConnectivityBits(LocalClientNum_t localClientNum, SessionData *session, unsigned int bits);

// 00501840  client_mp/party_local.h:161 (1401A7860)
int Party_PacketIsFromHost(PartyData_s *party, netadr_t from)
{
	if (!party->inParty)
		return 0;
	return NET_CompareAdr(party->currentHost.addr, from) || (from.type == NA_LOOPBACK && party->areWeHost);
}

// client_mp/party_local.h (1401C45A0)
int Party_PacketIsFromPotentialHost(PartyData_s *party, netadr_t from)
{
	if (!party->joiningAnotherParty)
		return 0;
	return NET_CompareAdr(party->potentialHost.addr, from) || (from.type == NA_LOOPBACK && party->areWeHost);
}

// 00516AF0  client_mp/party.cpp:2247 (1401C8920, which the compiler made read g_lobbyData instead of its argument)
// The team of the member with this xuid; 0 when there is none (the server warns, at most every half second).
int Party_GetAssignedTeam(PartyData_s *party, unsigned long long xuid)
{
	T6_STATIC int lastPrintTime T6_AT("Party_GetAssignedTeam", "lastPrintTime");

	(void)party;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = g_lobbyData.partyMembers[i];
		if (member.status > 1 && member.player == xuid)
			return member.teamInfo.team;
	}
	lastPrintTime = Sys_Milliseconds();
	return 0;
}

// 0051A850  client_mp/party.cpp:2436 (1401C8A60): "localJoinFailed", the host has no room for this controller's player
void PartyClient_HandleLocalJoinFailed(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (!Party_IsRunning(party) || IsServerRunning())
		return;
	// the client's number, in the parameter the made-up name calls a controller
	StoreSetControllerInUse((ControllerIndex_t)Com_ControllerIndex_GetLocalClientNum(localControllerIndex), false);
}

// 00520350  client_mp/party.cpp:5295 (1401CEBB0): "ph", the host's heartbeat, answered with ours
void PartyClient_HandleHeartbeat(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!Party_IsRunning(party) || !Party_PacketIsFromHost(party, from))
		return;
	PartyMigrate_ClientRead(party, localControllerIndex, msg);
	PartyClient_SendHeartbeatAck(party, localControllerIndex);
	Party_HostPacketReceived(party);
	Party_AddHostConnectivity(party);
}

// 00518A80  client_mp/party.cpp (1401CF250): "voicefail", a member who can't hear us
void Party_HandleVoiceFailMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	const int clientNum = atoi(Cmd_Argv(1));
	Party_SetVoiceConnectivityBits(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), party->session,
		party->session->dyn.voiceConnectivityBits & ~(1u << (clientNum & 0x1F)));
}

// 00520750  client_mp/party.cpp:5608 (1401CF300): "endparty"
void PartyClient_HandleEndParty(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!party->inParty || party->areWeHost || !Party_PacketIsFromHost(party, from))
		return;
	const char *reason = Cmd_Argv(1);
	if (party->joiningAnotherParty)
		return;
	if (party->partyId == 1 && !party->party_systemActive)
		Party_StopParty(party, false);
	else
		PartyClient_HostTimedOut(party, localControllerIndex, reason);
}

// 0051E140  client_mp/party.cpp:5641 (1401CF3D0): "badleague", our league team can't play here
void PartyClient_HandleBadLeague(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!party->inParty || party->areWeHost || !Party_PacketIsFromHost(party, from) || com_errorEntered)
		return;
	if (g_partyData.inParty && !party->partyId && Party_HostXuid(party) == Party_HostXuid(&g_partyData))
		Party_StopParty(&g_partyData, false);
	Party_StopParty(party, false);
	Com_Error(ERR_DROP, "@LEAGUE_INVALID_TEAM");
}

// 0051E230  client_mp/party.cpp:5676 (1401CF550): "kicked"
void PartyClient_HandleKicked(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!party->inParty || party->areWeHost || !Party_PacketIsFromHost(party, from))
		return;
	const char *reason = Cmd_Argv(1);
	if (party->joiningAnotherParty)
		return;
	if (!reason)
		reason = "@XBOXLIVE_PARTYENDED";
	PartyClient_DisconnectFromHost(party, localControllerIndex, reason, false, true);
}

// 00520810  client_mp/party.cpp:5699 (1401CF610): "endpartykeeptogether", the lobby ends but the party stays one
void PartyClient_HandleEndPartyKeepPartyTogether(PartyData_s *party, ControllerIndex_t localControllerIndex,
	netadr_t from, msg_t *msg)
{
	if (!party->inParty || party->areWeHost || !Party_PacketIsFromHost(party, from))
		return;
	if (party == &g_lobbyData && Party_HostXuid(&g_lobbyData) == Party_HostXuid(&g_partyData))
	{
		PartyClient_DisconnectFromHost(&g_lobbyData, localControllerIndex, "", true, true);
		return;
	}
	if (party->joiningAnotherParty)
		return;
	const char *reason = Cmd_Argv(1);
	if (party->partyId == 1 && !party->party_systemActive)
		Party_StopParty(party, false);
	else
		PartyClient_HostTimedOut(party, localControllerIndex, reason);
}

// 00518F70  client_mp/party.cpp:6416 (1401D1150): "leaguestatsreq"
void Party_HandleLeagueStatsRequest(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (Party_IsRunning(party))
		Party_SendLeagueStats(party, localControllerIndex, atoi(Cmd_Argv(1)));
}

// 0051E2F0  client_mp/party.cpp:6598 (1401D16D0): "pawake", our party's host is back in it: leave a lobby they aren't
// the host of
void PartyClient_PartyAwakeMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (party->areWeHost || !party->inParty)
		return;
	const unsigned long long hostXuid = MSG_ReadInt64(msg);
	if (g_lobbyData.inParty && Party_HostXuid(&g_partyData) == hostXuid && Party_HostXuid(&g_lobbyData) != hostXuid)
		Party_StopParty(&g_lobbyData, true);
}

// 0051E3B0  client_mp/party.cpp:6622 (1401D1750): "leaderleft", our party's leader left the lobby and we go too
void PartyClient_LeaderLeftMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!Party_IsRunning(party) || !Party_PacketIsFromHost(party, from) || party != &g_lobbyData)
		return;
	if (Party_HostXuid(&g_partyData) == MSG_ReadInt64(msg))
		PartyClient_DisconnectFromHost(&g_lobbyData, localControllerIndex, "", false, true);
}

// 005190B0  client_mp/party.cpp:6671 (1401D17F0): "challengeack", the dedicated server took our challenge's answer
void PartyClient_HandleChallengeAck(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (g_lobbyData.inParty && g_lobbyData.currentHost.isDedicated && Party_PacketIsFromHost(party, from))
		party->serverChallenge = 0;
}

// 00518010  client_mp/party.cpp:4009 (1401CC070): tells the player of a probation they were just given
void Party_CheckGivenProbation(PartyData_s *party, ControllerIndex_t localControllerIndex)
{
	if (party->potentialHost.accepted != 1)
		return;
	if (LiveStats_Probation_CheckForProbation(localControllerIndex, GAMEMODE_PUBLIC_MATCH, true))
		UI_OpenMenu(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), "popup_public_givenprobation");
	if (LiveStats_Probation_CheckForProbation(localControllerIndex, GAMEMODE_LEAGUE_MATCH, true))
		UI_OpenMenu(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), "popup_league_givenprobation");
}

// 0051F6C0  client_mp/party.cpp:7242 (1401D6AA0): applies a playlist entry's rules and shows its map and game type
void Party_SetupPlayList(ControllerIndex_t localControllerIndex, int playlistEntry)
{
	if (Playlist_RunRules(localControllerIndex, playlistEntry) && !Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH) &&
		Dvar_GetBool(tu2_partyCheckRulesOnSetup))
		Party_CheckPlaylistRules(localControllerIndex);
	Dvar_SetString(party_mapname, UI_GetMapDisplayName(Store_DvarGetString(ui_mapname)));
	Party_SetGameTypeName(Store_DvarGetString(ui_gametype));
}

// 0051F850  client_mp/party.cpp:7292 (1401AF5B0): back to the playlist entry before the current one
void Party_ChoosePreviousPlaylist(ControllerIndex_t localControllerIndex)
{
	if (!Com_SessionMode_IsPublicOnlineGame())
		return;
	const int current = g_lobbyData.currentEntry;
	g_lobbyData.currentEntry = current ? (current - 1) % 8 : 7;
	g_lobbyData.lastEntries[current] = 0xFF;
	const int entry = g_lobbyData.lastEntries[g_lobbyData.currentEntry];
	PartyHost_GamestateChanged(&g_lobbyData, "ChoosePreviousPlaylist");
	Party_SetupPlayList(CONTROLLER_INDEX_0, entry);  // the Store's one controller, whatever the argument
}

#endif
