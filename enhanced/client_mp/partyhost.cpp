// client_mp/partyhost.cpp, enhanced: the join request checks what the original only asserted (P0032).
//
// PartyHost_HandleJoinPartyRequest handles a message any player who can reach the lobby host sends, and its two checks
// on that message are asserts, which the Store build (no asserts) doesn't have:
// - B0120: newSubPartyCount, a byte from the message, indexes an array of MAX_PARTY_MEMBERS (18) subparties on the
//   stack. A count of 19 or more writes entries past it: up to 237 entries of 0x1E0 bytes over the host's stack, with
//   bytes the sender chooses. Here a count outside [0, MAX_PARTY_MEMBERS) drops the request, which is the original's
//   own bounds assert made a check: it rejects 18 as well (the array would just hold it), and -1, an overrun
//   message's answer.
// - B0134: once the message runs out, MSG_ReadBit answers -1 for good and the ban loop reads it as "another xuid", so a
//   truncated request holds the host in the loop forever. The original asserts the message hasn't overrun after each
//   xuid; here an overrun drops the request. A request cut where a leftover byte happens to give the loop a 0 bit
//   leaves the loop instead, and the original then handles it as if it were whole, with the overrun reads' -1 as its
//   values: here a message that has overrun by the end of the loop is dropped too.
// A request these checks drop gets no answer, like one from an address DemonWare doesn't know. Every well-formed
// request is handled exactly as before: the body is src/client_mp/partyhost.cpp's, with the asserts made checks and
// the overrun tested once more after the loop. Every truncated request is dropped, wherever it was cut.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\client_mp\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "partyhost.cpp"
#define T6_SOURCE "client_mp/partyhost.cpp"

#include <string.h>

#include "client_mp/party.h"
#include "qcommon/qcommon.h"
#include "t6_assert.h"
#include "universal/q_shared.h"

// 0052CE20  client_mp/partyhost.cpp:5787 (static; Store MP 1401E7820)
// Enhanced (P0032): rejects a subparty count the stack array can't hold (B0120) and a request that runs out before its
// end (B0134).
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
	const unsigned long long lanChalRespKey = MSG_ReadInt64(msg);
	const int playlistID = MSG_ReadByte(msg);
	const int ping = MSG_ReadShort(msg);
	const int clientChangelist = MSG_ReadLong(msg);
	const int newSubPartyCount = MSG_ReadByte(msg);
	if ((unsigned)newSubPartyCount >= MAX_PARTY_MEMBERS)  // P0032/B0120: was only bcassert(newSubPartyCount, ...)
		return;

	SubpartyInfo newSubPartyInfo[MAX_PARTY_MEMBERS];
	memset(newSubPartyInfo, 0, sizeof(newSubPartyInfo));
	for (int i = 0; i < newSubPartyCount; ++i)
	{
		newSubPartyInfo[i].count = MSG_ReadByte(msg);
		newSubPartyInfo[i].searchStartUTC = MSG_ReadLong(msg);
		newSubPartyInfo[i].skill = MSG_ReadFloat(msg);
	}

	while (MSG_ReadBit(msg))
	{
		const unsigned long long xuid = MSG_ReadInt64(msg);
		if (msg->overflowed)  // P0032/B0134: was only assert(!msg->overflowed)
			return;
		if (Party_IsInTempBannedXuidList(xuid))
		{
#ifndef T6_STORE
			Com_DPrintf(11, "Received joinParty but XUID %llu in party is banned. Telling them it failed\n", xuid);
#endif
			Party_MsgPrint(NS_SERVER, from, va("%ipartyJoinFailed banned", party->partyId), false);
			return;
		}
	}
	if (msg->overflowed)  // P0032/B0134: a request cut short leaves the loop on a stray 0 bit; it isn't a request
		return;

#ifndef T6_STORE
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
