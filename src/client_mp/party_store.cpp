// client_mp/party.cpp (CoDMPServer_PC: party.obj), the Store build's functions: a party member's side of the lobby.
// The handlers' names come from the table of messages at 1408E7330 (text, function), whose texts are the server's.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/party.cpp"

#include <stdlib.h>
#include <string.h>

#include "client/client.h"
#include "client_mp/party_local.h"
#include "ddl/ddl.h"
#include "ddl/ddl_state.h"
#include "demo/demo.h"
#include "live/live.h"
#include "t6_static.h"
#include "ui/ui.h"
#include "universal/com_tasks_store.h"
#include "universal/q_shared.h"

extern const dvar_t *ui_demoname;
extern "C" void StoreSetControllerInUse(ControllerIndex_t controller, bool inUse);  // Com_LocalClient_SetBeingUsed
extern int com_errorEntered;
extern const dvar_t *tu2_partyCheckRulesOnSetup;
extern const dvar_t *ui_mapname;
extern const dvar_t *ui_gametype;
extern const dvar_t *party_mapname;
extern const dvar_t *party_gametype;
void Dvar_SetString(const dvar_t *dvar, const char *value);
bool Playlist_RunRules(ControllerIndex_t controllerIndex, int playlistEntryNum);
const char *UI_GetMapDisplayName(const char *mapName);
void UI_OpenMenu(LocalClientNum_t localClientNum, const char *menuName);
void LUI_ClosePopup(LocalClientNum_t localClientNum, const char *menuName);
bool LiveStats_Probation_CheckForProbation(ControllerIndex_t controllerIndex, eGameModes mode, bool showMessage);
extern const dvar_t *party_maxlocalplayers;
extern const dvar_t *tu2_stopPartyForPlaylistRules;
extern const dvar_t *tu2_delayComErrorForPlaylistRules;
extern bool s_canSetConfigDvars;
int Playlist_GetCurrentId();
enum PlaylistLockState
{
	PLS_UNLOCKED = 0,
	PLS_XP = 2,
	PLS_PLEVEL = 3,
};
PlaylistLockState Playlist_IsLocked(ControllerIndex_t controllerIndex, int playlistId);
const char *UI_GetPlaylistDescription(LocalClientNum_t localClientNum, int playlistId, PlaylistLockState lockState);
int DDL_Lookup_MoveTo(const ddlState_t *fromState, const char *name, ddlState_t *toState);
void MSG_ReadData(msg_t *msg, void *data, int len);
void Demo_ReadHeartbeat(LocalClientNum_t localClientNum, PartyData_s *party, msg_t *msg);
void Cmd_ExecuteSingleCommand(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, itemDef_s *item,
	const char *text, bool fromRemoteConsole);
struct PartyProber;
void PartyProber_StartInvite(PartyProber *prober, ControllerIndex_t controllerIndex, XSESSION_INFO *sessionInfo,
	int publicSlots, int partyId, bool isDedicated);
extern unsigned char store_profileBuffers[][0x7D3];  // name made up: the player profile's DDL buffers
extern ddlState_t store_profileRootState;            // name made up: the root of the profile's DDL
// name made up (1403370E0): changes a profile variable and does what goes with some of them
bool Store_SetProfileInt(ControllerIndex_t controllerIndex, ddlState_t *state, int value, unsigned char *buffer);
extern const dvar_t *party_mergingJitter;
extern bool g_acceptingInvite;
extern "C" int store_uiRefresh_menuType;
void sub_1404071C0(LocalClientNum_t localClientNum, int menu);  // UI_SetActiveMenu
void Cbuf_ExecuteBuffer(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, itemDef_s *item,
	const char *buffer);

// The DemonWare library's (demonware/)
template <class T>
class bdSingleton
{
public:
	static T *getInstance();
};
class bdTrulyRandomImpl
{
public:
	unsigned int getRandomUInt() const;
};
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

// 00516020  client_mp/party.cpp:1100 (1401C5F00)
ClientNum_t Party_FindMemberByController(PartyData_s *party, ControllerIndex_t controller)
{
	const netsrc_t networkID = Com_ControllerIndex_GetNetworkID(controller);
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = party->partyMembers[i];
		if (member.status > 1 && Live_XUIDIsLocalPlayer(member.player) &&
			member.platformAddr.netAddr.localNetID == networkID)
			return (ClientNum_t)i;
	}
	return INVALID_CLIENT_INDEX;
}

// 005160B0  client_mp/party.cpp:1146 (1401C5FB0): how many players voted for this; our own vote is the party's
int Party_GetVetoCount(PartyData_s *party, voteWinner_e voteType)
{
	int count = 0;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = party->partyMembers[i];
		if (member.status <= 2)
			continue;
		if ((Live_XUIDIsLocalPlayer(member.player) ? party->veto : member.vetoedMap) == voteType)
			++count;
	}
	return count;
}

// client_mp/partyui.cpp (1401F5690): the players on a team, without those whose special flag 2 is set
int PartyUI_CountTeamMembers(PartyData_s *party, int team)
{
	int count = 0;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = party->partyMembers[i];
		if (!(member.specialFlags & 2) && member.status > 2 && member.teamInfo.team == team)
			++count;
	}
	return count;
}

// 008C9B10  live/live.cpp:1296 (inlined, and so without a symbol of its own): the error is raised later, by the frame
extern char s_comErrorString[1024] __asm__("t6s@live/live.cpp@@s_comErrorString");
extern bool s_shouldComError __asm__("t6s@live/live.cpp@@s_shouldComError");
static inline void Live_DelayedComError(const char *comErrorString)
{
	I_strncpyz(s_comErrorString, comErrorString, sizeof(s_comErrorString));
	s_shouldComError = true;
}

// 0051CA50  client_mp/party.cpp:3835 (1401CB770): whether we may play the current playlist; if not the lobby ends with
// the reason
bool Party_CheckPlaylistRules(ControllerIndex_t localControllerIndex)
{
	if (!Com_SessionMode_IsPublicOnlineGame())
		return true;
	const int playlistId = Playlist_GetCurrentId();
	const PlaylistLockState lockState = Playlist_IsLocked(localControllerIndex, playlistId);
	if (lockState == PLS_UNLOCKED)
		return true;
	char comErrorString[1024];
	Com_sprintf(comErrorString, sizeof(comErrorString), "%s",
		lockState == PLS_XP || lockState == PLS_PLEVEL
			? "MPUI_PLAYLIST_LOCKED_FOR_LEVEL"
			: UI_GetPlaylistDescription(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), playlistId, lockState));
	if (Dvar_GetBool(tu2_stopPartyForPlaylistRules))
		Party_StopParty(&g_lobbyData, false);
	if (Dvar_GetBool(tu2_delayComErrorForPlaylistRules))
		Live_DelayedComError(comErrorString);
	else
		Com_Error(ERR_DROP, "%s", comErrorString);
	return false;
}

// 00518900  client_mp/party.cpp:5320 (1401CECB0): "rejoin", back to the party through its session. As on the server
// nothing checks who sent it.
void PartyClient_HandleReconnect(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!Party_IsRunning(party) || IsServerRunning() || party->rejoining)
		return;
	XSESSION_INFO newSessionInfo;
	MSG_ReadData(msg, &newSessionInfo, sizeof(newSessionInfo));
	const int publicSlots = MSG_ReadByte(msg);
	const int privateSlots = MSG_ReadByte(msg);
	party->rejoining = true;
	party->inParty = 0;
	Party_SetMigrateActive(party, false);
	party->potentialHost.addr = from;
	party->potentialHost.sessionInfo = newSessionInfo;
	party->potentialHost.numPrivateSlots = privateSlots;
	party->potentialHost.numPublicSlots = publicSlots;
	party->potentialHost.lastPacketTime = 0;
	party->potentialHost.lastPacketSentTime = 0;
	PartyProber_StartInvite(nullptr, localControllerIndex, &newSessionInfo, publicSlots, 1, false);
}

// 005212E0  client_mp/party.cpp:6116 (1401D0950): "playdemo", the theater lobby's host starts the film
void PartyClient_HandlePlayDemoMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!Party_IsRunning(party) || !party->inParty ||
		(party == &g_partyData && !g_serverSession.dyn.sessionHandle))
		return;
	if (Dvar_GetInt(party_maxlocalplayers) < (clientGameStates[0].flags & 1))
	{
		Com_Error(ERR_DROP, "EXE_ERR_MAX_LOCAL_PLAYERS");
		return;
	}
	if (!Party_PacketIsFromHost(party, from) || !XSESSION_INFO_HasID(&party->currentHost.sessionInfo))
		return;
	if (g_partyData.party_systemActive)  // Party_Sleep, inlined
	{
		g_partyData.party_systemActive = 0;
		if (g_partyData.joiningAnotherParty)
			Party_JoinAttemptFailed(&g_partyData, localControllerIndex, "@XBOXLIVE_CANTJOINSESSION");
	}
	const char *command = va("demo_play %s", Store_DvarGetString(ui_demoname));
	Cmd_ExecuteSingleCommand(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), localControllerIndex, nullptr,
		command, false);
	Party_HostPacketReceived(party);
	Party_AddHostConnectivity(party);
	Party_ResetReportedConnStates();
}

// 00518C50  client_mp/party.cpp:6180 (1401D0C20): "stopdemo"
void PartyClient_HandleStopDemoMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!Party_IsRunning(party) || !party->inParty ||
		(party == &g_partyData && !g_serverSession.dyn.sessionHandle))
		return;
	if (!Party_PacketIsFromHost(party, from) || !XSESSION_INFO_HasID(&party->currentHost.sessionInfo))
		return;
	Demo_End(false);
	Party_SetUIPlayerCount(&g_lobbyData);
	Live_SetLobbyPresence(localControllerIndex);
	Party_HostPacketReceived(party);
	Party_AddHostConnectivity(party);
	Party_ResetReportedConnStates();
}

// 00518DE0  client_mp/party.cpp:6243 (1401D0DE0): "demoh", where the host's film is
void PartyClient_HandleDemoHeartbeatMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (!Party_IsRunning(party) || !Com_GameMode_IsMode(GAMEMODE_THEATER) || !party->inParty ||
		(party == &g_partyData && !g_serverSession.dyn.sessionHandle))
		return;
	if (!Party_PacketIsFromHost(party, from) || !XSESSION_INFO_HasID(&party->currentHost.sessionInfo))
		return;
	Demo_ReadHeartbeat(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), party, msg);
	Party_HostPacketReceived(party);
}

// Name made up (1401D0F10, not on the server): "profiles", the members' profiles the host has news of, acknowledged
// with a bit for each. Nothing checks who sent it.
void PartyClient_HandleProfilesMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!Party_IsRunning(party))
		return;
	const int updateTime = atoi(Cmd_Argv(1));
	int received = 0;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		if (!MSG_ReadBit(msg))
			continue;
		PartyMemberProfile &profile = party->partyProfiles[i];
		MSG_ReadData(msg, profile.DDL, sizeof(profile.DDL));
		const PartyMember &member = party->partyMembers[i];
		if (member.status > 2 && (!party->inParty || member.platformAddr.netAddr.type != NA_LOOPBACK))
		{
			profile.updateTime = updateTime;
			Party_MemberProfileChanged(party, localControllerIndex, (ClientNum_t)i);
		}
		received |= 1 << i;
	}
	const char *message = va("%iprofilesack %d %d", party->partyId, updateTime, received);
	NET_OutOfBandPrint(Com_ControllerIndex_GetNetworkID(localControllerIndex), party->currentHost.addr, message);
}

// Name made up (1401D10D0, not on the server): "profileack", the host has our profile as of this time
void PartyClient_HandleProfileAckMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (!Party_IsRunning(party))
		return;
	const ClientNum_t memberIndex = Party_FindMemberByController(party, localControllerIndex);
	if (memberIndex >= 0)
		party->partyProfiles[memberIndex].ackTime = atoi(Cmd_Argv(1));
}

// Name made up (1401D15C0, not on the server): "partyprivacy", who may join the party, which its host changed. Also kept
// in our profile (party_privacyStatus), whatever the number.
void PartyClient_HandlePartyPrivacyMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (!Party_IsRunning(party))
		return;
	if (!Party_PacketIsFromHost(party, from) && !Party_PacketIsFromPotentialHost(party, from))
		return;
	const int privacyStatus = MSG_ReadByte(msg);
	if ((Com_SessionMode_IsMode(SESSIONMODE_ONLINE) && Com_SessionMode_IsMode(SESSIONMODE_PRIVATE) &&
			party == &g_lobbyData) ||
		party == &g_partyData)
	{
		ddlState_t state;
		if (DDL_Lookup_MoveTo(&store_profileRootState, "party_privacyStatus", &state))
			Store_SetProfileInt(localControllerIndex, &state, privacyStatus, store_profileBuffers[localControllerIndex]);
	}
	party->privacyStatus = privacyStatus;
}

// 00515D50  client_mp/party.cpp:876 (1401C5330): the players, without those whose special flag 2 is set
int PartyClient_CountMembers(PartyData_s *party)
{
	if (!party->inParty)
		return 0;
	int count = 0;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
		count += party->partyMembers[i].status > 2 && !(party->partyMembers[i].specialFlags & 2);
	return count;
}

// 00515E50  client_mp/party.cpp:934 (1401C5760): the players from a slot on whose machine has this address
int Party_CountMembersAtAddr(PartyData_s *party, netadr_t addr, int startSlot)
{
	if (!party->party_systemActive || !party->inParty)
		return 0;
	int count = 0;
	for (int i = startSlot; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = party->partyMembers[i];
		if (member.status <= 2)
			continue;
		if ((addr.type == NA_LOOPBACK && member.platformAddr.netAddr.type == NA_LOOPBACK) ||
			!NET_CompareBaseAdrSigned(&addr, &member.platformAddr.netAddr))
			++count;
	}
	return count;
}

// client_mp/party.cpp (1401CE2D0, the loop of the server's 00518550): a bit for each member, or reserved slot, at an
// address
unsigned int Party_GetConnectivityBitsForAddress(PartyData_s *party, netadr_t addr)
{
	unsigned int bits = 0;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = party->partyMembers[i];
		if (member.status > 1 && !NET_CompareBaseAdrSigned(&addr, &member.platformAddr.netAddr))
			bits |= 1u << i;
	}
	return bits;
}

// Name made up (1401C6A50, the end of the server's Party_ClearJoinParty 0051BE60): when lobbies may merge next. Divides
// by party_mergingJitter.
void Party_SetLastSessionSearch(PartyData_s *party)
{
	const unsigned int jitter = Dvar_GetInt(party_mergingJitter);
	const unsigned int delay = bdSingleton<bdTrulyRandomImpl>::getInstance()->getRandomUInt() % jitter;
	party->mergeData.lastSessionSearch = delay + Sys_Milliseconds();
}

// 0051BE60  client_mp/party.cpp:1427 (inlined)
static inline void Party_ClearJoinParty(PartyData_s *party)
{
	party->joiningAnotherParty = 0;
	party->localPlayerFlags[0] &= ~1;
	Party_SetLastSessionSearch(party);
}

// 0051BEE0  client_mp/party.cpp:1442 (1401C6B00): an invitation we were taking up is off, and the other party's session
// with it
void PartyClient_CleanUpInviteSessions(PartyData_s *party)
{
	if (!g_acceptingInvite)
		return;
	PartyData_s *other = &g_lobbyData;
	if (party == &g_lobbyData)
	{
		if (g_partyData.inParty)
			return;
		other = &g_partyData;
	}
	Party_ClearJoinParty(other);
	other->session->dyn.sessionHandle = false;
	memset(&other->session->dyn.sessionInfo, 0, sizeof(other->session->dyn.sessionInfo));
}

// 0051C960  client_mp/party.cpp:2409 (1401C89B0)
void Party_JoinAttemptFailed(PartyData_s *party, ControllerIndex_t localControllerIndex, const char *reason)
{
	const netadr_t addr = party->potentialHost.addr;
	NET_OutOfBandPrint(NS_SERVER, addr, va("%idis", party->partyId));
	PartyClient_CleanUpInviteSessions(party);
	Party_StopParty(party, false);
	Party_ClearJoinParty(party);
	Com_Error(ERR_DROP, "%s", reason);
}

// 0051F8E0  client_mp/party.cpp:1781 (1401C7770): the host is gone. In a public lobby the others look for a new one;
// anywhere else, or for a member the session doesn't know, that is the end of it.
void PartyClient_HostTimedOut(PartyData_s *party, ControllerIndex_t localControllerIndex, const char *reason)
{
	if (!PartyMigrate_IsEnabled(party))
	{
		PartyClient_DisconnectFromHost(party, localControllerIndex, reason ? reason : "@XBOXLIVE_PARTYENDED", false, true);
		return;
	}
	// Live_GetOurClientNum, inlined
	int ourClientNum = 0;
	while (ourClientNum < MAX_PARTY_MEMBERS && !(party->session->dyn.users[ourClientNum].registered &&
		party->session->dyn.users[ourClientNum].xuid == s_winUserData[localControllerIndex].xuid))
		++ourClientNum;
	if (ourClientNum >= MAX_PARTY_MEMBERS)
	{
		Party_StopParty(party, false);
		return;
	}
	const ClientNum_t hostNum = party->currentHost.hostNum;
	if (PartyMigrate_MigrateActive(party, localControllerIndex))
	{
		if (party->session->dyn.users[hostNum].registered)
			PartyClient_RemovePartyMember(party, hostNum, false);
		return;
	}
	// PartyClient_RemoveAllPartyMembersAtSlotAddress, inlined
	const netadr_t hostAddr = party->partyMembers[hostNum].platformAddr.netAddr;
	if (party->partyMembers[hostNum].status)
	{
		for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
		{
			if (party->partyMembers[i].status > 2 &&
				!NET_CompareBaseAdrSigned(&hostAddr, &party->partyMembers[i].platformAddr.netAddr))
				PartyClient_RemovePartyMember(party, (ClientNum_t)i, false);
		}
	}
	if (party->currentHost.isDedicated)
		party->currentHost.isDedicated = false;
	Party_SetMigrateActive(party, true);
	if (!PartyMigrate_MigrateActive(party, localControllerIndex))
		PartyClient_DisconnectFromHost(party, localControllerIndex, reason ? reason : "@XBOXLIVE_PARTYENDED", false, true);
	party->currentHost.lastPacketTime = 0;
}

// 00517CB0  client_mp/party.cpp:3807 (1401CB5E0): shows a lobby's menu, with its config files run first when asked to
void PartyClient_SwitchToLobby(ControllerIndex_t localControllerIndex, int menu, bool resetDvars, bool runRules,
	const char *configFile, const char *secondConfigFile)
{
	if (resetDvars)
	{
		s_canSetConfigDvars = true;
		Cbuf_ExecuteBuffer(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), localControllerIndex, nullptr,
			va("exec %s", configFile));
		if (secondConfigFile)
			Cbuf_ExecuteBuffer(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), localControllerIndex, nullptr,
				va("exec %s", secondConfigFile));
		if (runRules)
			Playlist_RunRules(localControllerIndex, g_lobbyData.lastEntries[g_lobbyData.currentEntry]);
		s_canSetConfigDvars = false;
	}
	if (clientUIActives[0].connectionState < CA_CONNECTING && !Demo_IsPlaying() &&
		(store_uiRefresh_menuType != menu || resetDvars))
		sub_1404071C0(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), menu);
}


struct TaskDefinition;
extern const TaskDefinition task_modifySession;  // live/live_sessions.cpp
bool Session_ModifyInProgress();
TaskRecord *TaskManager2_TaskGetInProgress(const TaskDefinition *definition);
bool TaskManager2_TaskIsPending(const TaskRecord *task);
void TaskManager2_ProcessTasks(ControllerIndex_t controllerIndex);
void Live_Base_PumpForController(ControllerIndex_t controllerIndex);
void Party_ReAddAllPlayers_Internal(PartyData_s *party);  // the server's has a bool, false here
void Live_UpdatePlayerNetAddr(SessionData *session, ClientNum_t clientNum, const netadr_t &addr);
extern "C" __declspec(dllimport) void __stdcall Sleep(unsigned long milliseconds);

// client_mp/party.cpp (1401C8E60): the game type's name for the lobby's menu
void Party_SetGameTypeName(const char *gametype)
{
	const int count = sharedUiInfo.numGameTypes;
	for (int i = 0; i < count; ++i)
	{
		if (!I_stricmp(gametype, sharedUiInfo.gameTypes[i].gameType))
		{
			gametype = UI_SafeTranslateString(sharedUiInfo.gameTypes[i].gameTypeName);
			break;
		}
	}
	Dvar_SetString(party_gametype, gametype);
}

// 0051A570  client_mp/party.cpp:1401 (1401C6940)
void Party_ReAddAllPlayers(PartyData_s *party)
{
	if (!Com_SessionMode_IsMode(SESSIONMODE_ONLINE) || (!IsServerRunning() && !Party_InParty(party)))
		return;
	if (TaskManager2_TaskIsInProgress(&task_modifySession))
	{
		while (Session_ModifyInProgress())  // Session_FinishModify, inlined
		{
			const TaskRecord *task = TaskManager2_TaskGetInProgress(&task_modifySession);
			while (TaskManager2_TaskIsPending(task))
			{
				TaskManager2_ProcessTasks(task->controllerIndex);
				Live_Base_PumpForController(task->controllerIndex);
				Sleep(1);
			}
		}
	}
	Party_ReAddAllPlayers_Internal(party);
}

// client_mp/party.cpp (1401C85F0)
ClientNum_t Party_FindMember(PartyData_s *party, netadr_t from)
{
	platformNetAdr addr;
	addr.netAddr = from;
	Com_IsDedicatedServer();
	if (from.type == NA_IP)
		dwNetadrToCommonAddr(from, addr.liveaddr.xnaddr.addrBuff, sizeof(addr.liveaddr), nullptr);
	return Party_FindMember(party, addr);
}

// 00516880  client_mp/party.cpp:2180 (1401C86B0): who is at an address. The Store compares the DemonWare address's
// place with the internet address again, so its second search, for a member whose internet address changed, finds only
// members the first one has returned already.
ClientNum_t Party_FindMember(PartyData_s *party, platformNetAdr playerAddr)
{
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = party->partyMembers[i];
		if (member.status && NET_CompareAdr(member.platformAddr.netAddr, playerAddr.netAddr))
			return (ClientNum_t)i;
	}
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		PartyMember &member = party->partyMembers[i];
		const netadr_t &a = member.platformAddr.netAddr;
		const netadr_t &b = playerAddr.netAddr;
		if (!member.status || b.type != NA_IP || *(const int *)a.ip != *(const int *)b.ip || a.port != b.port ||
			a.type != b.type || a.serverID != b.serverID || a.localNetID != b.localNetID)
			continue;
		if ((int)Session_FindRegisteredUser(party->session, member.player) >= 0)
		{
			if (party->session->dyn.users[i].registered)
				Live_UpdatePlayerNetAddr(party->session, (ClientNum_t)i, playerAddr.netAddr);
			if (party->presenceSession && party->presenceSession->dyn.users[i].registered)
				Live_UpdatePlayerNetAddr(party->presenceSession, (ClientNum_t)i, playerAddr.netAddr);
		}
		member.platformAddr.netAddr = playerAddr.netAddr;
		return (ClientNum_t)i;
	}
	return (ClientNum_t)-1;
}
#endif
