// client_mp/partyhost.cpp (CoDMPServer_PC: partyhost.obj)
//
// The lobby host's side of the party. So far its handling of a request to join.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\client_mp\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "partyhost.cpp"
#define T6_SOURCE "client_mp/partyhost.cpp"

#include <string.h>

#include "client_mp/party.h"
#include "qcommon/qcommon.h"
#include "t6_assert.h"
#include "universal/q_shared.h"

// 005249D0  client_mp/partyhost.cpp:3627 (inlined in the Store build, e.g. PartyHost_HandleJoinPartyRequest 1401E7820)
// Drops the DemonWare connection to an address no party member is at any more. Xbox 360 connections are left alone.
void Party_CloseDWConnectionIfDone(PartyData_s *party, netadr_t addr)
{
	if (Party_CountMembersAtAddr(party, addr, 0))
		return;
#ifndef T6_STORE
	// The Store has no such test: its client is never the Xbox 360, and it has no Com_GetClientPlatform to call.
	if (Com_GetClientPlatform() == CLIENT_PLATFORM_XENON)
		return;
#endif
	dwCloseConnection(&addr);
}

// 0052CE20  client_mp/partyhost.cpp:5787 (static; Store MP 1401E7820)
// A player's request to join the lobby: the client's versions, its subparties and the players it brings, which are
// checked against the lobby's recent bans before PartyHost_AttemptJoinParty decides. The answer goes back out of
// band: "partyaccept" (sent twice) or "partyJoinFailed" with the reason.
//
// Two checks here are asserts only, so the Store build (no asserts) does without them:
// - B0120: nothing bounds newSubPartyCount, a byte from the message, so a count of 19 or more writes subparty entries
//   past the 18 the stack array holds (stride 0x1E0 in the Store, 0x14C on the server). The assert's bound is stricter
//   than the array (it rejects 18 too).
// - B0134: once the message runs out MSG_ReadBit answers -1 for good, which the ban loop takes as "another xuid", so a
//   truncated request never leaves the loop.
// The enhanced build fixes both (enhanced/client_mp/partyhost.cpp).
void PartyHost_HandleJoinPartyRequest(PartyData_s *party, ControllerIndex_t localControllerIndex, netadr_t from,
	msg_t *msg)
{
	platformNetAdr platNetAddr;
	if (!Party_NetAdrToPlatformNetAdr(from, &platNetAddr))
	{
#ifndef T6_STORE
		Com_DPrintf(11, "Rejecting incoming party member\n");
		Com_DPrintf(11, "Reason: Invalid Address\n");
#endif
		return;
	}

	const int netVersion = MSG_ReadLong(msg);
	const int msgChecksum = MSG_ReadLong(msg);
	const int playlistVersion = MSG_ReadLong(msg);
	const unsigned long long lanChalRespKey = MSG_ReadInt64(msg);  // the server's build drops it (unused there)
	const int playlistID = MSG_ReadByte(msg);
	const int ping = MSG_ReadShort(msg);
	const int clientChangelist = MSG_ReadLong(msg);
	const int newSubPartyCount = MSG_ReadByte(msg);

	SubpartyInfo newSubPartyInfo[MAX_PARTY_MEMBERS];
	memset(newSubPartyInfo, 0, sizeof(newSubPartyInfo));
	bcassert_at(5820, newSubPartyCount, MAX_PARTY_MEMBERS);
	for (int i = 0; i < newSubPartyCount; ++i)  // B0120: unbounded where the assert is compiled out
	{
		newSubPartyInfo[i].count = MSG_ReadByte(msg);
		newSubPartyInfo[i].searchStartUTC = MSG_ReadLong(msg);
		newSubPartyInfo[i].skill = MSG_ReadFloat(msg);
	}

	while (MSG_ReadBit(msg))  // B0134: never ends once the message has run out (MSG_ReadBit answers -1)
	{
		const unsigned long long xuid = MSG_ReadInt64(msg);
		assert_at(5833, !msg->overflowed);
		if (Party_IsInTempBannedXuidList(xuid))
		{
#ifndef T6_STORE
			Com_DPrintf(11, "Received joinParty but XUID %llu in party is banned. Telling them it failed\n", xuid);
#endif
			Party_MsgPrint(NS_SERVER, from, va("%ipartyJoinFailed banned", party->partyId), false);
			return;
		}
	}

#ifndef T6_STORE
	// A development dvar the Store doesn't have: fail every join with the reason it names.
	const char *forcedReason = Dvar_GetString(party_forceJoinFailureReason);
	if (*forcedReason)
	{
		Party_MsgPrint(NS_SERVER, from, va("%ipartyJoinFailed %s", party->partyId, forcedReason), false);
		return;
	}
#endif

	JoinPartyResponse response;
	response.failureReason = nullptr;
	response.challenge = 0;
	if (PartyHost_AttemptJoinParty(party, localControllerIndex, from, netVersion, msgChecksum, playlistVersion,
			playlistID, lanChalRespKey, ping, newSubPartyCount, clientChangelist, newSubPartyInfo, &response))
	{
		Party_MsgPrint(NS_SERVER, from,
			va("%ipartyaccept %x %i", party->partyId, response.challenge, party->currentHost.hostNum), true);
		return;
	}
	assert_at(5860, response.failureReason != 0);
	Party_MsgPrint(NS_SERVER, from, va("%ipartyJoinFailed %s", party->partyId, response.failureReason), false);
	if (Dvar_GetBool(party_disconnectPlayerOnJoinFailed))
		Party_CloseDWConnectionIfDone(party, from);
}
