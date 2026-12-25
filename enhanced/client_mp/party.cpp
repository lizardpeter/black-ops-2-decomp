// client_mp/party.cpp, enhanced: four lobby messages are taken from the host only (P0189).
//
// A player's game acts on these messages from the lobby's host, and the original doesn't look at who sent them:
// - B0323: "rejoin" ends the lobby and joins the session named in the message, at the sender's address. Anyone who could
//   reach the player could move them to a session of their choice.
// - B0324: "profiles" replaces the members' profiles.
// - B0325: "voicefail" stops voice to a member; "localJoinFailed" takes a local player out.
// Here the sender has to be the host, or the host of the party being joined: the test the original makes for
// "partyprivacy" (1401D15C0). It leaves out no message of the original's own. A host sends "rejoin" only to answer
// "memberJoin" (1401E7BF0), which a player only ever sends to the host of the party being joined (1401C8FC0, called by
// 1401D9B00 with potentialHost while joiningAnotherParty is set); "localJoinFailed" answers "localJoin", sent to the
// current host (1401C8BDC); the other two go from a host to its members. "profiles" is sent again until it's
// acknowledged, so one that arrives while the lobby changes hosts isn't lost.
// The bodies are src/client_mp/party_store.cpp's. The Store builds only: the reference server plays no one's client.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/party.cpp"

#include <stdlib.h>
#include <string.h>

#include "client/client.h"
#include "client_mp/party_local.h"
#include "universal/q_shared.h"

extern "C" void StoreSetControllerInUse(ControllerIndex_t controller, bool inUse);  // Com_LocalClient_SetBeingUsed
void MSG_ReadData(msg_t *msg, void *data, int len);
struct PartyProber;
void PartyProber_StartInvite(PartyProber *prober, ControllerIndex_t controllerIndex, XSESSION_INFO *sessionInfo,
	int publicSlots, int partyId, bool isDedicated);
void Party_SetVoiceConnectivityBits(LocalClientNum_t localClientNum, SessionData *session, unsigned int bits);

static bool PacketIsFromOurHost(PartyData_s *party, netadr_t from)
{
	return Party_PacketIsFromHost(party, from) || Party_PacketIsFromPotentialHost(party, from);
}

// 0051A850  client_mp/party.cpp:2436 (Store MP 1401C8A60)
void PartyClient_HandleLocalJoinFailed(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	if (!Party_IsRunning(party) || IsServerRunning())
		return;
	if (!PacketIsFromOurHost(party, from))  // B0325
		return;
	// the client's number, in the parameter the made-up name calls a controller
	StoreSetControllerInUse((ControllerIndex_t)Com_ControllerIndex_GetLocalClientNum(localControllerIndex), false);
}

// 00518A80  client_mp/party.cpp (Store MP 1401CF250)
void Party_HandleVoiceFailMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!PacketIsFromOurHost(party, from))  // B0325
		return;
	const int clientNum = atoi(Cmd_Argv(1));
	Party_SetVoiceConnectivityBits(Com_ControllerIndex_GetLocalClientNum(localControllerIndex), party->session,
		party->session->dyn.voiceConnectivityBits & ~(1u << (clientNum & 0x1F)));
}

// 00518900  client_mp/party.cpp:5320 (Store MP 1401CECB0)
void PartyClient_HandleReconnect(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!Party_IsRunning(party) || IsServerRunning() || party->rejoining)
		return;
	if (!PacketIsFromOurHost(party, from))  // B0323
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

// Name made up (Store MP 1401D0F10)
void PartyClient_HandleProfilesMsg(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from, msg_t *msg)
{
	if (!Party_IsRunning(party))
		return;
	if (!PacketIsFromOurHost(party, from))  // B0324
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
#endif  // T6_STORE
