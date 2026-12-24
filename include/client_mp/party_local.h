// client_mp/party_local.h: what the lobby's own files share (the server's header of this name), Store build only: the
// small functions its compiler inlined, and the ones reconstructed code calls.
#pragma once
#ifdef T6_STORE

#include "client_mp/party.h"
#include "client_mp/partymigrate.h"
#include "game/g_scr_main_store.h"
#include "live/live_sessions.h"
#include "qcommon/qcommon.h"
#include "win32/win_shared.h"

// 006D1D60  qcommon/net_chan.cpp:1361 (inlined): 0 when both are the same address. localNetID 4 (the server, or any
// packet source) goes with any other; an address that isn't an internet one is its type and localNetID.
inline int NET_CompareAdrSigned(const netadr_t *a, const netadr_t *b)
{
	if (a->type != b->type)
		return a->type - b->type;
	if (a->localNetID != b->localNetID && a->localNetID != NS_SERVER && b->localNetID != NS_SERVER)
		return a->localNetID - b->localNetID;
	if (a->type != NA_IP)
		return 0;
	if (a->serverID != b->serverID)
		return a->serverID - b->serverID;
	if (a->port != b->port)
		return a->port - b->port;
	int difference = 0;
	for (int i = 0; i < 4 && !difference; ++i)
		difference = a->ip[i] - b->ip[i];
	return difference;
}

// 006D1B20  qcommon/net_chan.cpp:1294 (inlined, with skipLocalClient): the same machine. A loopback or bot address is
// its port; an internet one leaves the port out.
inline int NET_CompareBaseAdrSigned(const netadr_t *a, const netadr_t *b)
{
	if (a->type != b->type)
		return a->type - b->type;
	if (a->type == NA_LOOPBACK || a->type == NA_BOT)
		return a->port - b->port;
	if (a->type != NA_IP)
		return 0;
	if (a->serverID != b->serverID)
		return a->serverID - b->serverID;
	int difference = 0;
	for (int i = 0; i < 4 && !difference; ++i)
		difference = a->ip[i] - b->ip[i];
	return difference;
}

// 006D1E20  qcommon/net_chan.cpp:1392 (inlined)
inline int NET_CompareAdr(const netadr_t &a, const netadr_t &b)
{
	return NET_CompareAdrSigned(&a, &b) == 0;
}

// 00518300  client_mp/party.cpp:5032 (inlined)
inline bool Party_IsRunning(PartyData_s *party)
{
	return party->party_systemActive == 1;
}

// client_mp/party.cpp (inlined)
inline bool Party_InParty(const PartyData_s *party)
{
	return party->party_systemActive == 1 && party->inParty;
}

// 00518350  client_mp/party.cpp (inlined)
inline bool Party_AreWeHost(PartyData_s *party)
{
	return party->areWeHost && party->inParty;
}

inline bool Com_SessionMode_IsPublicOnlineGame()
{
	return Com_SessionMode_IsMode(SESSIONMODE_ONLINE) && !Com_SessionMode_IsMode(SESSIONMODE_PRIVATE);
}

// The player who hosts a party.
inline unsigned long long Party_HostXuid(const PartyData_s *party)  // name made up: written out at each use
{
	return party->partyMembers[party->currentHost.hostNum].player;
}

// The session's id is set (compared with a zeroed bdSecurityID).
inline bool XSESSION_INFO_HasID(const XSESSION_INFO *info)  // name made up: written out at each use
{
	for (unsigned char c : info->sessionID.ab)
	{
		if (c)
			return true;
	}
	return false;
}

inline int Session_PublicSlots(const SessionData *session)
{
	return session->dyn.publicSlots;
}

inline int Session_PrivateSlots(const SessionData *session)
{
	return session->dyn.privateSlots;
}

struct LeagueStats;

// party.cpp
int Party_PacketIsFromHost(PartyData_s *party, netadr_t from);
int Party_PacketIsFromPotentialHost(PartyData_s *party, netadr_t from);
ClientNum_t Party_FindMember(PartyData_s *party, netadr_t from);
ClientNum_t Party_FindMember(PartyData_s *party, platformNetAdr playerAddr);
int Party_GetAssignedTeam(PartyData_s *party, unsigned long long xuid);
void Party_StopParty(PartyData_s *party, bool keepPartyTogether);
void PartyClient_DisconnectFromHost(PartyData_s *party, ControllerIndex_t localControllerIndex, const char *reason,
	bool keepPartyTogether, bool showError);
void PartyClient_HostTimedOut(PartyData_s *party, ControllerIndex_t localControllerIndex, const char *reason);
void PartyClient_SendHeartbeatAck(PartyData_s *party, ControllerIndex_t localControllerIndex);
int PartyClient_CountMembers(PartyData_s *party);
void Party_SendLeagueStats(PartyData_s *party, ControllerIndex_t localControllerIndex, int timestamp);
void Party_MemberProfileChanged(PartyData_s *party, ControllerIndex_t localControllerIndex, ClientNum_t memberIndex);
bool Party_ReadMember(PartyMember *member, msg_t *msg, bool fromClient);
void Party_SetupPlayList(ControllerIndex_t localControllerIndex, int playlistEntry);
bool Party_CheckPlaylistRules(ControllerIndex_t localControllerIndex);
unsigned int Party_GetConnectivityBitsForAddress(PartyData_s *party, netadr_t addr);  // name made up

ClientNum_t Party_FindMemberByController(PartyData_s *party, ControllerIndex_t controller);
enum voteWinner_e
{
	NOT_VOTED_ANY_MAP = 0,
	VOTED_ROTATIONAL_MAP = 1,
	VOTED_PREVIOUS_MAP = 2,
	VOTED_NEXT_ROTATIONAL_MAP = 3,
};
int Party_GetVetoCount(PartyData_s *party, voteWinner_e voteType);
int PartyUI_CountTeamMembers(PartyData_s *party, int team);  // partyui.cpp
void PartyClient_RemovePartyMember(PartyData_s *party, ClientNum_t memberIndex, bool swapping);
void PartyClient_CleanUpInviteSessions(PartyData_s *party);
void Party_SetLastSessionSearch(PartyData_s *party);  // name made up
void Party_JoinAttemptFailed(PartyData_s *party, ControllerIndex_t localControllerIndex, const char *reason);

// partyhost.cpp
bool PartyHost_HasRoomFor(PartyData_s *party, int players);  // name made up
ClientNum_t PartyHost_FindOldestZombieSlot(PartyData_s *party);
void PartyHost_AddAnonymousMemberAtSlot(PartyData_s *party, ClientNum_t memberIndex, netadr_t *addr,
	unsigned int challenge);
void PartyHost_GamestateChanged(PartyData_s *party, const char *reason);
void PartyHost_MemberInfoChanged(PartyData_s *party, ClientNum_t memberIndex);
void PartyHost_MarkPacketReceivedForClients(PartyData_s *party, netadr_t from);
void PartyHost_RemovePlayer(PartyData_s *party, ClientNum_t memberIndex, bool removeFromSession, const char *reason);
void PartyHost_RemoveAllPartyMembersAtSlotAddress(PartyData_s *party, ClientNum_t memberIndex, bool removeFromSession,
	const char *reason);
void PartyHost_SetLeagueDataState(PartyData_s *party, int memberIndex, LeagueDataState state, const char *teamName);

// partymigrate.cpp
void PartyMigrate_HostRead(PartyData_s *party, ControllerIndex_t localControllerIndex, msg_t *msg, netadr_t from);
bool PartyMigrate_IsEnabled(PartyData_s *party);
void Party_SetMigrateActive(PartyData_s *party, bool state);
bool PartyMigrate_MigrateActive(PartyData_s *party, ControllerIndex_t localControllerIndex);

// elsewhere
void Demo_End(bool showEndMessage);
void Live_SetLobbyPresence(ControllerIndex_t controllerIndex);
extern const dvar_t *party_playerCount;

// 00533EB0  client_mp/partyui.cpp:1119 (inlined)
inline void Party_SetUIPlayerCount(PartyData_s *party)
{
	Dvar_SetInt(party_playerCount, party->party_systemActive ? PartyClient_CountMembers(party) : 0);
}

bool IsServerRunning();
void Party_SetGameTypeName(const char *gametype);  // name made up (1401C8E60)

// 00518550  client_mp/party.cpp:5120 (inlined): who can hear the members at this member's address
inline unsigned int Party_GetConnectivityBitsForClientAddress(PartyData_s *party, ClientNum_t clientNum)
{
	if (clientNum == 18 || party->partyMembers[clientNum].status < 3)
		return 0;
	return Party_GetConnectivityBitsForAddress(party, party->partyMembers[clientNum].platformAddr.netAddr);
}

// The host has been heard from (written out in each message's handler).
inline void Party_HostPacketReceived(PartyData_s *party)  // name made up
{
	party->currentHost.lastPacketTime = Sys_Milliseconds();
	party->hostTimeouts = 0;
}

inline void Party_AddHostConnectivity(PartyData_s *party)  // name made up
{
	party->session->dyn.voiceConnectivityBits |=
		Party_GetConnectivityBitsForClientAddress(party, party->currentHost.hostNum);
}

// 00518AC0  client_mp/party.cpp:5922 (inlined)
inline void Party_ResetReportedConnStates()
{
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
		g_lobbyData.partyMembers[i].reportedConnState = 0;
}

#endif
