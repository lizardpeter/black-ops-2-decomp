// client_mp/partyhost.cpp (CoDMPServer_PC: partyhost.obj), the Store build's functions: the lobby host's side. The
// handlers' names come from the table of messages (text, function) that has PartyHost_HandleCantHearMsg's address, whose
// texts are the server's.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/partyhost.cpp"

#include <stdlib.h>
#include <string.h>

#include "client_mp/party_local.h"
#include "demo/demo.h"
#include "t6_static.h"
#include "universal/q_shared.h"

extern "C" __declspec(dllimport) void Sleep(unsigned long dwMilliseconds);
extern const dvar_t *party_disconnectPlayerOnRemoval;
extern const dvar_t *party_reconnectToClientOnTimeout;
void UI_CloseMenu(LocalClientNum_t localClientNum, const char *menuName);
void MSG_ReadData(msg_t *msg, void *data, int len);
char *MSG_ReadString(msg_t *msg, char *string, unsigned int maxChars);
void League_MSGReadStats(msg_t *msg, LeagueStats *stats);
int Playlist_GetCurrentId();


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
	UI_CloseMenu(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), "popup_reconnectingtoparty");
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

#endif
