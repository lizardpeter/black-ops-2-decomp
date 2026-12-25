// client_mp/partyhost.cpp (CoDMPServer_PC: partyhost.obj), the Store build's functions: the lobby host's side. The
// handlers' names come from the table of messages (text, function) that has PartyHost_HandleCantHearMsg's address, whose
// texts are the server's.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/partyhost.cpp"

#include <stdlib.h>
#include <string.h>

#include "client_mp/party_local.h"
#include "demo/demo.h"
#include "game_mp/g_local_mp.h"
#include "t6_static.h"
#include "universal/q_shared.h"

extern "C" __declspec(dllimport) void Sleep(unsigned long dwMilliseconds);
extern const dvar_t *party_disconnectPlayerOnRemoval;
extern const dvar_t *party_reconnectToClientOnTimeout;
void LUI_ClosePopup(LocalClientNum_t localClientNum, const char *menuName);
void MSG_ReadData(msg_t *msg, void *data, int len);
char *MSG_ReadString(msg_t *msg, char *string, unsigned int maxChars);
void League_MSGReadStats(msg_t *msg, LeagueStats *stats);
int Playlist_GetCurrentId();
extern const dvar_t *ui_demoname;
extern const dvar_t *party_maxplayers;
extern const dvar_t *party_isPreviousMapVoted;
extern const dvar_t *party_forceMemberUpdateOnVoiceConnectivityBits;
extern const dvar_t *ui_mapname;
extern const dvar_t *ui_gametype;
extern const dvar_t *sv_running;
void Dvar_SetBoolFromSource(const dvar_t *dvar, bool value, DvarSetSource source);
bool PartyHost_PlayerJustConnected(PartyData_s *party, ClientNum_t memberIndex);
bool Voice_RegisterRemotePlayer(ControllerIndex_t controllerIndex, SessionData *session, unsigned long long xuid,
	ClientNum_t clientNum);
void PartyHost_StoreMapVoteStats(ControllerIndex_t controllerIndex, const char *mapname);
void Party_SendNewLobbyToAddr(PartyData_s *party, XSESSION_INFO *sessionInfo, int publicSlots, int privateSlots,
	int partyId, unsigned int challenge, netadr_t addr, int isDedicated);
// name made up (140577C00): keeps a joining player's answer to the LAN challenge
void Store_SetLanChallengeResponse(int memberIndex, unsigned long long response);


static inline netadr_t &Party_MemberAddr(PartyData_s *party, int memberIndex)  // name made up: written out at each use
{
	return party->partyMembers[memberIndex].platformAddr.netAddr;
}

// 00521E30  client_mp/partyhost.cpp:379 (1401DB6F0)
void PartyHost_SetLeagueDataState(PartyData_s *party, int memberIndex, LeagueDataState state, const char *teamName)
{
	PartyMemberLeagueData &data = party->memberLeagueData[memberIndex];
	data.state = state;
	data.stateChangeTime = Sys_Milliseconds();
	if (teamName)
		I_strncpyz(data.teamName, teamName, sizeof(data.teamName));
}

// 0052D5D0  client_mp/partyhost.cpp:2114 (1401DEE80)
void PartyHost_KickPlayer(PartyData_s *party, ClientNum_t memberIndex, const char *reason)
{
	if (party->partyMembers[memberIndex].status > 2)
		Party_MsgPrint(NS_SERVER, Party_MemberAddr(party, memberIndex), va("%ikicked %s", party->partyId, reason), true);
	PartyHost_RemoveAllPartyMembersAtSlotAddress(party, memberIndex, false, nullptr);
}

// 00524060  client_mp/partyhost.cpp:2717 (1401E0550): the match starts; sent twice
void PartyHost_SendGo(PartyData_s *party, ControllerIndex_t localControllerIndex, int partyMemberSlot,
	const char *mapname, const char *gametype)
{
	const bool privateMatch = Com_GameMode_IsMode(GAMEMODE_PRIVATE_MATCH);
	const bool wagerMatch = Com_GameMode_IsMode(GAMEMODE_WAGER_MATCH);
	const bool leagueMatch = Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH);
	const char *message = va("%igo %i %i %i %i %i %s %s", party->partyId, Playlist_GetCurrentId(),
		party->lastEntries[party->currentEntry], privateMatch, wagerMatch, leagueMatch, mapname, gametype);
	for (int i = 0; i < 2; ++i)
	{
		NET_OutOfBandPrint(NS_SERVER, Party_MemberAddr(party, partyMemberSlot), message);
		Sleep(1);
	}
}

// 0052B8B0  client_mp/partyhost.cpp:2746 (1401E0660): "finishedloadingdemo"
void PartyHost_HandleFinishedLoadingDemoMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (!Party_IsRunning(party) || !party->areWeHost)
		return;
	const ClientNum_t memberSlot = Party_FindMember(party, from);
	if (memberSlot < 0)
		return;
	party->partyMembers[memberSlot].finishedLoadingDemo = true;
	demo.loadedTime = Sys_Milliseconds();
	PartyHost_MemberInfoChanged(party, memberSlot);
	PartyHost_MarkPacketReceivedForClients(party, from);
}

// 005290C0  client_mp/partyhost.cpp:4525 (1401E4080): with no public slots the uninvited players take private ones; with
// some, the ones past that count are dropped
void PartyHost_DropPlayersToMatchSlots(PartyData_s *party, int publicSlots, int privateSlots)
{
	if (!Party_IsRunning(party) || !Party_AreWeHost(party))
		return;
	int publicMembersUsed = 0;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		PartyMember &member = party->partyMembers[i];
		if (member.status <= 2 || member.invited)
			continue;
		if (!publicSlots)
		{
			member.invited = true;
			PartyHost_MemberInfoChanged(party, (ClientNum_t)i);
			continue;
		}
		if (++publicMembersUsed <= publicSlots)
			continue;
		PartyHost_RemovePlayer(party, (ClientNum_t)i, true, "@EXE_SERVERISFULL");
		const netadr_t addr = member.platformAddr.netAddr;
		if (Dvar_GetBool(party_disconnectPlayerOnRemoval))
			Party_CloseDWConnectionIfDone(party, addr);
	}
}

// 00525A50  client_mp/partyhost.cpp:5417 (1401E66D0): "echoreq", a client measures the way to us
void PartyHost_HandleEchoRequest(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (party->areWeHost)
		NET_OutOfBandPrint(NS_SERVER, from, va("%iechoreply %s", 2, Cmd_Argv(1)));
}

// 0052D870  client_mp/partyhost.cpp:6092 (1401E8380): "member", a player tells about themselves. The Store has neither
// the server's check of the clan tag nor the one that the xuid stays the same.
void PartyHost_HandleMemberMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!Party_IsRunning(party) || !party->areWeHost)
		return;
	const ClientNum_t memberSlot = Party_FindMember(party, from);
	if (memberSlot < 0)
		return;
	if (Dvar_GetBool(party_reconnectToClientOnTimeout) && party == &g_partyData &&
		g_partyData.partyMembers[memberSlot].status < 4)
		g_partyData.partyMembers[memberSlot].status = 3;
	if (Party_ReadMember(&party->partyMembers[memberSlot], msg, true))
		PartyHost_MemberInfoChanged(party, memberSlot);
}

// 00525D50  client_mp/partyhost.cpp:6275 (1401E8940): "canthear", passed on as "voicefail" to the player who can't be
// heard
void PartyHost_HandleCantHearMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	const unsigned int remoteClient = atoi(Cmd_Argv(1));
	if (remoteClient >= MAX_PARTY_MEMBERS)
		return;
	const ClientNum_t memberSlot = Party_FindMember(party, from);
	if (memberSlot < 0)
		return;
	Party_MsgPrint(NS_SERVER, Party_MemberAddr(party, remoteClient), va("%ivoicefail %i", party->partyId, memberSlot),
		false);
}

// 005297A0  client_mp/partyhost.cpp (1401E8A20): "dis", a client leaves. The connection is kept while the party
// (g_partyData, whichever this one is) has someone at the address.
void PartyHost_HandleClientDisconnect(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (!Party_IsRunning(party))
	{
		char reason[1024];
		MSG_ReadString(msg, reason, sizeof(reason));
		return;
	}
	if (!party->areWeHost)
		return;
	const ClientNum_t memberSlot = Party_FindMember(party, from);
	if (memberSlot < 0)
		return;
	PartyHost_RemovePlayer(party, memberSlot, false, "");
	LUI_ClosePopup(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), "popup_reconnectingtoparty");
	if (Dvar_GetBool(party_disconnectPlayerOnRemoval))
		Party_CloseDWConnectionIfDone(&g_partyData, from);
}

// 005260A0  client_mp/partyhost.cpp:6510 (1401E95A0): "profile", a member's profile, acknowledged with its number
void PartyHost_HandleProfileMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!party->areWeHost)
		return;
	const ClientNum_t memberIdx = Party_FindMember(party, from);
	if (memberIdx < 0)
		return;
	const int updateTime = atoi(Cmd_Argv(1));
	MSG_ReadData(msg, party->partyProfiles[memberIdx].DDL, sizeof(party->partyProfiles[memberIdx].DDL));
	Party_MemberProfileChanged(party, localControllerIndex, memberIdx);
	NET_OutOfBandPrint(NS_SERVER, from, va("%iprofileack %d", party->partyId, updateTime));
}

// 00526190  client_mp/partyhost.cpp:6537 (1401E96C0): "profilesack", which members' profiles this one has, as of when
void PartyHost_HandleProfilesAckMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (!party->areWeHost)
		return;
	const ClientNum_t memberIdx = Party_FindMember(party, from);
	if (memberIdx < 0)
		return;
	const int time = atoi(Cmd_Argv(1));
	const int received = atoi(Cmd_Argv(2));
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		if ((received & (1 << i)) && party->partyProfiles[i].updateTime <= time)
			party->partyProfiles[memberIdx].acked |= 1 << i;
	}
}

// 00529BC0  client_mp/partyhost.cpp (1401E9A80): "pgs". What the Store's build leaves of it and of
// PartyHost_HandleProposedKick (0052DA00, "pkick"), which the linker made one function: the server's only report and
// check.
void PartyHost_HandleProposedGamestate(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (party->areWeHost)
		Party_FindMember(party, from);
}

// 0052DAE0  client_mp/partyhost.cpp:6670 (1401E9AB0): "leaguestats", a member's league record. The Store has no check
// of the record's hash.
void PartyHost_HandleLeagueStats(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!party->areWeHost)
		return;
	const ClientNum_t memberIndex = Party_FindMember(party, from);
	if (memberIndex < 0)
		return;
	PartyMemberLeagueData &data = party->memberLeagueData[memberIndex];
	if (data.state != LEAGUE_DATA_REQUESTING_BASE || data.stateChangeTime != atoi(Cmd_Argv(1)))
		return;
	memset(&data.outcomes, 0, sizeof(data.outcomes));
	data.teamID = MSG_ReadInt64(msg);
	data.subdivisionID = MSG_ReadInt64(msg);
	data.divisionID = MSG_ReadLong(msg);
	data.memberCount = MSG_ReadLong(msg);
	League_MSGReadStats(msg, &data.outcomes.base);
	PartyHost_SetLeagueDataState(party, memberIndex, LEAGUE_DATA_BASE_RECEIVED, Cmd_Argv(2));
}

// 005264C0  client_mp/partyhost.cpp:6747 (1401E9C60): "leagueoutcomesack"
void PartyHost_HandleLeagueOutcomesAck(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (!party->areWeHost)
		return;
	const ClientNum_t memberIndex = Party_FindMember(party, from);
	if (memberIndex < 0 || party->memberLeagueData[memberIndex].state != LEAGUE_DATA_SENDING_OUTCOMES)
		return;
	if (party->memberLeagueData[memberIndex].stateChangeTime == atoi(Cmd_Argv(1)))
		PartyHost_SetLeagueDataState(party, memberIndex, LEAGUE_DATA_OUTCOMES_ACKED, Cmd_Argv(2));
}

// 005265A0  client_mp/partyhost.cpp:6785 (1401E9D70): "emblemupdate", passed on to every other member
void PartyHost_HandleLeagueEmblemUpdate(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (!party->areWeHost)
		return;
	const ClientNum_t memberIndex = Party_FindMember(party, from);
	if (memberIndex < 0)
		return;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		if (party->partyMembers[i].status > 2 && i != memberIndex)
			NET_OutOfBandPrint(NS_SERVER, Party_MemberAddr(party, i),
				va("%iembleminvalidate %s", party->partyId, Cmd_Argv(1)));
	}
}

// Name made up (1401DBC00): the members, the slots reserved for joining players and this many more fit the party
bool PartyHost_HasRoomFor(PartyData_s *party, int players)
{
	int anonymousPlayers = 0;  // PartyHost_CountAnonymousPlayers, inlined
	if (party->inParty)
	{
		for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
			anonymousPlayers += party->partyMembers[i].status == 2;
	}
	const int members = PartyClient_CountMembers(party);
	return anonymousPlayers + members + players <= Dvar_GetInt(party_maxplayers);
}

// 00521EF0  client_mp/partyhost.cpp:412 (1401DB920): the slot of the player who left longest ago, or -1
ClientNum_t PartyHost_FindOldestZombieSlot(PartyData_s *party)
{
	int oldest = INVALID_CLIENT_INDEX;
	int oldestTime = Sys_Milliseconds();
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = party->partyMembers[i];
		if (member.status == 1 && member.lastPacketTime < oldestTime)
		{
			oldest = i;
			oldestTime = member.lastPacketTime;
		}
	}
	return (ClientNum_t)oldest;
}

// 0052A1D0  client_mp/partyhost.cpp:479 (1401DBB40): reserves a slot for a player who may join
void PartyHost_AddAnonymousMemberAtSlot(PartyData_s *party, ClientNum_t memberIndex, netadr_t *addr,
	unsigned int challenge)
{
	PartyMember &member = party->partyMembers[memberIndex];
	if (party->session->dyn.users[memberIndex].registered)
		PartyHost_RemovePlayer(party, memberIndex, false, "");
	memset(&member, 0, sizeof(member));
	member.status = 2;
	member.challenge = challenge;
	member.lastPacketTime = Sys_Milliseconds();
	member.platformAddr.netAddr = *addr;
}

// 0052A270  client_mp/partyhost.cpp:592 (1401DBD90)
bool PartyHost_AddAnonymousMember(PartyData_s *party, netadr_t *addr, unsigned int challenge,
	unsigned long long lanChalRespKey)
{
	if (Session_PublicSlots(party->session) == PartyClient_CountMembers(party))
		return false;
	if (!PartyHost_HasRoomFor(party, 1))
		return false;
	int memberIndex = 0;
	while (memberIndex < MAX_PARTY_MEMBERS && party->partyMembers[memberIndex].status)
		++memberIndex;
	if (memberIndex >= MAX_PARTY_MEMBERS)
	{
		memberIndex = PartyHost_FindOldestZombieSlot(party);
		if (memberIndex < 0)
			return false;
		PartyHost_RemovePlayer(party, (ClientNum_t)memberIndex, false, "");
	}
	Store_SetLanChallengeResponse(memberIndex, lanChalRespKey);
	PartyHost_AddAnonymousMemberAtSlot(party, (ClientNum_t)memberIndex, addr, challenge);
	return true;
}

// 005278C0  client_mp/partyhost.cpp:213 (1401DB000): how many players at most could still join, less playersJoining. In a running
// public team game that is what fills the smallest team. With teams and none of them allowed it divides by zero.
int PartyHost_GetMaxFreeSlots(PartyData_s *party, int playersJoining)
{
	if (party->partyId || !party->teamBased || !Com_SessionMode_IsPublicOnlineGame() || !IsServerRunning())
		return Dvar_GetInt(party_maxplayers) - playersJoining;
	const int maxPlayers = Dvar_GetInt(party_maxplayers);
	int teamCount = 1;
	if (party->teamBased)
	{
		teamCount = 0;
		for (int team = 1; team < 9; ++team)
			teamCount += (party->allowedTeams & (1 << team)) != 0;
	}
	int players = 0;
	for (int team = 1; team < 9; ++team)
		players += PartyUI_CountTeamMembers(party, team);
	const int allowedTeams = party->allowedTeams;
	int smallest = 0x7FFFFFFF;
	for (int team = 1; team < 9; ++team)
	{
		if (!(allowedTeams & (1 << team)))
			continue;
		const int members = PartyUI_CountTeamMembers(party, team);
		if (members <= smallest)
			smallest = members;
	}
	if (smallest == 0x7FFFFFFF)
		smallest = 0;
	const int freeSlots = maxPlayers / teamCount - smallest - playersJoining + players;
	return freeSlots < 0 ? 0 : freeSlots;
}

// 00524750  client_mp/partyhost.cpp:3358 (1401E1F30, which the compiler made use g_lobbyData instead of its argument):
// the theater lobby's film stops, everywhere
void PartyHost_StopDemo(PartyData_s *party, ControllerIndex_t localControllerIndex)
{
	(void)party;
	if (!Party_IsRunning(&g_lobbyData) || !g_lobbyData.inParty || !g_lobbyData.areWeHost)
		return;
	g_lobbyData.hostData.expectedPlayers = 0;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = g_lobbyData.partyMembers[i];
		if (member.status <= 2)
			continue;
		if (member.platformAddr.netAddr.type == NA_LOOPBACK)
			Party_ResetReportedConnStates();
		else
		{
			// PartyHost_SendStopDemo, inlined: sent twice
			for (int k = 0; k < 2; ++k)
				NET_OutOfBandPrint(NS_SERVER, member.platformAddr.netAddr,
					va("%istopdemo %s", g_lobbyData.partyId, Store_DvarGetString(ui_demoname)));
		}
		++g_lobbyData.hostData.expectedPlayers;
	}
	Demo_End(false);
	Party_SetUIPlayerCount(&g_lobbyData);
	Live_SetLobbyPresence(localControllerIndex);
}

// 0052C8C0  client_mp/partyhost.cpp:5428 (1401E6760): "pha", a client's answer to our heartbeat. A client we aren't the
// host of any more is told of our lobby; one who should be in the running match is sent into it.
void PartyHost_HandleHeartbeatAck(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!party->areWeHost)
	{
		if (party->inParty && !party->partyId && Com_SessionMode_IsPublicOnlineGame())
			Party_SendNewLobbyToAddr(party, &party->session->dyn.sessionInfo, Session_PublicSlots(party->session),
				Session_PrivateSlots(party->session), party->partyId, party->currentHost.challenge, from,
				party->currentHost.isDedicated);
		return;
	}
	PartyHost_MarkPacketReceivedForClients(party, from);
	const ClientNum_t memberSlot = Party_FindMember(party, from);
	if (IsServerRunning() && memberSlot >= 0)
		PartyHost_SendGo(party, localControllerIndex, memberSlot, Store_DvarGetString(ui_mapname),
			Store_DvarGetString(ui_gametype));
	PartyMigrate_HostRead(party, localControllerIndex, msg, from);
}

// 00523EB0  client_mp/partyhost.cpp:2645 (inlined): whether to tell the others
static inline bool PartyHost_UpdateBitsIfNeeded(int *bits, int newBits)
{
	if (*bits != newBits)
	{
		*bits = newBits;
		return true;
	}
	return Dvar_GetBool(party_forceMemberUpdateOnVoiceConnectivityBits);
}

// 00525C70  client_mp/partyhost.cpp:6236 (1401E8750): "ihear", who this member can hear
void PartyHost_HandleIHearMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!party->areWeHost)
		return;
	const ClientNum_t memberIndex = Party_FindMember(party, from);
	if (memberIndex < 0)
		return;
	const int bits = atoi(Cmd_Argv(1)) | Party_GetConnectivityBitsForClientAddress(party, party->currentHost.hostNum);
	// PartyHost_UpdateVoiceConnectivityBits, inlined
	PartyMember &member = party->partyMembers[memberIndex];
	if (member.status > 2 &&
		(PartyHost_UpdateBitsIfNeeded(&party->session->dyn.users[memberIndex].voiceConnectivityBits, bits) ||
			PartyHost_UpdateBitsIfNeeded(&member.voiceConnectivityBits, bits)))
		PartyHost_MemberInfoChanged(party, memberIndex);
	if (Dvar_GetBool(sv_running))
		level.clients[memberIndex].voiceConnectivityBits = bits;
}

// universal/dvar.cpp (inlined). The value's first byte is compared whatever the dvar's type is.
static inline void Dvar_SetBoolIfChanged(const dvar_t *dvar, bool value)
{
	if (dvar && *(const unsigned char *)&dvar->current != value)
		Dvar_SetBoolFromSource(dvar, value, DVAR_SOURCE_INTERNAL);
}

// 00527590  client_mp/partyhost.cpp:7548 (inlined)
static inline voteWinner_e PartyHost_DetermineVoteWinner(PartyData_s *party)
{
	const int nextMap = Party_GetVetoCount(party, VOTED_NEXT_ROTATIONAL_MAP);
	const int previousMap = Party_GetVetoCount(party, VOTED_PREVIOUS_MAP);
	const int thisMap = Party_GetVetoCount(party, VOTED_ROTATIONAL_MAP);
	int most = nextMap > previousMap ? nextMap : previousMap;
	if (most < thisMap)
		most = thisMap;
	party->hostData.votePossible = 2;
	if (most == thisMap)
	{
		Dvar_SetBoolIfChanged(party_isPreviousMapVoted, false);
		return VOTED_ROTATIONAL_MAP;
	}
	if (most == nextMap)
	{
		Dvar_SetBoolIfChanged(party_isPreviousMapVoted, false);
		return VOTED_NEXT_ROTATIONAL_MAP;
	}
	Dvar_SetBoolIfChanged(party_isPreviousMapVoted, true);
	return VOTED_PREVIOUS_MAP;
}

// 0052A040  client_mp/partyhost.cpp:7661 (1401EB5F0): the vote is over, and the map that won is loaded
void PartyHost_EnterStartReadyState(PartyData_s *party, ControllerIndex_t localControllerIndex,
	LocalClientNum_t localClientNum)
{
	party->enteringStartReadyState = false;
	const voteWinner_e winner = PartyHost_DetermineVoteWinner(party);
	const int entryBefore = g_lobbyData.currentEntry ? (g_lobbyData.currentEntry - 1) % 8 : 7;
	if (winner == VOTED_NEXT_ROTATIONAL_MAP)
	{
		Cbuf_AddText(localClientNum, "xplaylistchoosegame\n");
		Cbuf_Execute(localClientNum, localControllerIndex);
	}
	else if (winner == VOTED_PREVIOUS_MAP && party->lastEntries[entryBefore % 8] != 0xFF)
	{
		Cbuf_AddText(localClientNum, "xplaylistchoosepreviousgame\n");
		Cbuf_Execute(localClientNum, localControllerIndex);
	}
	const char *mapname = Store_DvarGetString(ui_mapname);
	if (mapname && *mapname && Party_GetVetoCount(party, winner) &&
		(winner == VOTED_ROTATIONAL_MAP || winner == VOTED_PREVIOUS_MAP) && Com_GameMode_IsMode(GAMEMODE_PUBLIC_MATCH))
		PartyHost_StoreMapVoteStats(localControllerIndex, mapname);
	PartyHost_GamestateChanged(party, "EnterStartReadyState");
}

// 00521D90  client_mp/partyhost.cpp:370 (1401DB390)
void PartyHost_ClearMembers(PartyData_s *party)
{
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		memset(&party->partyMembers[i], 0, sizeof(party->partyMembers[i]));
		memset(&party->memberLeagueData[i], 0, sizeof(party->memberLeagueData[i]));
	}
}

// 0052B6D0  client_mp/partyhost.cpp (1401DEF50): everyone on a player's machine leaves with them
void PartyHost_RemoveAllPartyMembersAtSlotAddress(PartyData_s *party, ClientNum_t memberIndex, bool tellThem,
	const char *reason)
{
	if (party->partyMembers[memberIndex].status <= 2)
		return;
	const netadr_t addr = Party_MemberAddr(party, memberIndex);
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		if (party->partyMembers[i].status <= 2)
			continue;
		const netadr_t memberAddr = Party_MemberAddr(party, i);
		Com_IsDedicatedServer();  // left of the server's choice of comparison (Com_UseRawUDP), its answer unused
		if (!NET_CompareBaseAdrSigned(&addr, &memberAddr))
			PartyHost_RemovePlayer(party, (ClientNum_t)i, tellThem, reason);
	}
}

// qcommon/com_clients.cpp (inlined): the controller of a packet's local address
static inline ControllerIndex_t Com_NetworkID_GetControllerIndex(netsrc_t networkID)
{
	if (networkID == NS_SERVER)
		return Com_LocalClient_GetControllerIndex(Com_LocalClients_GetPrimary());
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (clientGameStates[i].networkID == networkID)
			return clientGameStates[i].controllerIndex;
	}
	return INVALID_CONTROLLER_PORT;
}

// 0052B7D0  client_mp/partyhost.cpp (1401DFEE0): a player is there, or there again
void PartyHost_MarkPacketReceivedForClients(PartyData_s *party, netadr_t from)
{
	const ClientNum_t slot = Party_FindMember(party, from);
	if (slot < 0)
		return;
	PartyMember &member = party->partyMembers[slot];
	member.lastPacketTime = Sys_Milliseconds();
	if (member.status != 1 || !PartyHost_PlayerJustConnected(party, slot))
		return;
	Voice_RegisterRemotePlayer(Com_NetworkID_GetControllerIndex(party->currentHost.addr.localNetID), party->session,
		member.player, slot);
	PartyHost_MemberInfoChanged(party, slot);
}

#endif
