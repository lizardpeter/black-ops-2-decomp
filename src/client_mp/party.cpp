// client_mp/party.cpp (CoDMPServer_PC: party.obj)
//
// The lobby and party. So far the changelist warning's test and the pieces of a join request the host's handler
// uses (client_mp/partyhost.cpp).
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\client_mp\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "party.cpp"
#define T6_SOURCE "client_mp/party.cpp"

#include "client_mp/party.h"
#include "qcommon/qcommon.h"
#include "t6_assert.h"

int Com_GetChangelist();

// 00516690  client_mp/party.cpp:1521 (inlined in the Store build, e.g. PartyHost_HandleJoinPartyRequest 1401E7820)
// An out-of-band party message, sent a second time when it matters that it arrives (the join accept).
void Party_MsgPrint(netsrc_t sock, netadr_t adr, const char *data, bool doubleSend)
{
	NET_OutOfBandPrint(sock, adr, data);
	if (doubleSend)
		NET_OutOfBandPrint(sock, adr, data);
}

// 00516730  client_mp/party.cpp:2113 (inlined in the Store build, e.g. PartyHost_HandleJoinPartyRequest 1401E7820)
// The address and, for an internet address when the platform doesn't send raw UDP, its DemonWare form. False when
// DemonWare doesn't know the address.
bool Party_NetAdrToPlatformNetAdr(netadr_t netAddr, platformNetAdr *platNetAddr)
{
	assert_at(2114, platNetAddr);
	platNetAddr->netAddr = netAddr;
	if (!Com_UseRawUDP() && netAddr.type == NA_IP)
	{
		if (!dwNetadrToCommonAddr(netAddr, platNetAddr->liveaddr.xnaddr.addrBuff, sizeof(platNetAddr->liveaddr),
				nullptr))
		{
#ifndef T6_STORE
			Com_PrintWarning(11, "Unable to get XNADDR for incoming packet from %i.%i.%i.%i\n",
				platNetAddr->netAddr.ip[0], platNetAddr->netAddr.ip[1], platNetAddr->netAddr.ip[2],
				platNetAddr->netAddr.ip[3]);
#endif
			return false;
		}
	}
	return true;
}

// 00517FC0  client_mp/party.cpp:4004 (Store MP 1401CBFE0, which inlines Com_GetChangelist: 0)
// Whether the party's host runs a build whose changelist is further from ours than party_maxChangeListDiff.
bool Party_ShouldDisplayChangelistWarning(PartyData_s *party)
{
	if (!party->inParty)
		return false;
	const int diff = Com_GetChangelist() - party->hostChangelist;
	return (diff < 0 ? -diff : diff) > Dvar_GetInt(party_maxChangeListDiff);
}

// 00519AF0  client_mp/party.cpp:8606 (inlined in the Store build, e.g. PartyHost_HandleJoinPartyRequest 1401E7820)
// Whether a player was banned from the lobby recently. Xuid 0 (no player) never is.
int Party_IsInTempBannedXuidList(unsigned long long xuid)
{
	if (!xuid)
		return 0;
	for (int i = 0; i < 16; ++i)
	{
		if (g_lobbyData.lobbyBans[i].bannedXuid == xuid)
			return 1;
	}
	return 0;
}
