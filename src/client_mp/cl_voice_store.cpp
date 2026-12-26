// client_mp/cl_voice.cpp (CoDMPServer_PC: cl_voice.obj), the Store build's functions: voice chat between the players,
// who can reach each other or not.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/cl_voice.cpp"

#include "client/client.h"
#include "client_mp/party_local.h"
#include "t6_static.h"

struct ClientVoicePacket_s
{
	unsigned char data[256];
	int dataSize;
};

struct voiceCommunication_t
{
	ClientVoicePacket_s voicePackets[10];
	int voicePacketCount;
	int voicePacketLastTransmit;
};
static_assert(sizeof(voiceCommunication_t) == 0xA30, "voiceCommunication_t");

extern voiceCommunication_t cl_voiceCommunication[1];
void CL_WriteVoicePacket(LocalClientNum_t localClientNum);

// 00514720  client_mp/cl_voice.cpp:1777 (1401C28B0): what was recorded goes out five times a second, or when ten packets
// wait
void CL_VoiceTransmit(LocalClientNum_t localClientNum)
{
	voiceCommunication_t &voice = cl_voiceCommunication[0];
	if (Sys_Milliseconds() - voice.voicePacketLastTransmit < 200 && voice.voicePacketCount < 10)
		return;
	if (voice.voicePacketCount > 0)
	{
		CL_WriteVoicePacket(localClientNum);
		voice.voicePacketCount = 0;
	}
	voice.voicePacketLastTransmit = Sys_Milliseconds();
}

// name made up (1401BFC10): the session's users on the machine at an address, a bit each
unsigned int Session_GetUsersAtAddress(SessionData *session, netadr_t addr)
{
	unsigned int bits = 0;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		if (session->dyn.users[i].registered && !NET_CompareBaseAdrSigned(&addr, &session->dyn.users[i].addr))
			bits |= 1u << i;
	}
	return bits;
}

// name made up (1401C0080): the session's users at 127.0.0.1, in either byte order
unsigned int Session_GetLocalhostUsers(SessionData *session)
{
	unsigned int bits = 0;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const unsigned char *ip = session->dyn.users[i].addr.ip;
		if (session->dyn.users[i].registered && ((ip[0] == 127 && !ip[1] && !ip[2] && ip[3] == 1) ||
			(ip[0] == 1 && !ip[1] && !ip[2] && ip[3] == 127)))
			bits |= 1u << i;
	}
	return bits;
}

// The host's number in a session of the lobby or the party, 0 for another session.
static inline int Session_GetHostNum(const SessionData *session)  // name made up: written out at each use
{
	if (g_lobbyData.session == session && g_lobbyData.inParty)
		return g_lobbyData.currentHost.hostNum;
	if ((g_partyData.session == session || g_partyData.presenceSession == session) && g_partyData.inParty)
		return g_partyData.currentHost.hostNum;
	return 0;
}

// client_mp/cl_voice.cpp (1401C0380): who we can hear, a bit each, which the host is told. The host's machine and our own
// always count.
void Party_SetVoiceConnectivityBits(LocalClientNum_t localClientNum, SessionData *session, unsigned int bits)
{
	session->dyn.voiceConnectivityBits = bits;
	const SessionUser &host = session->dyn.users[Session_GetHostNum(session)];
	if (host.registered)
	{
		const int hostNum = Session_GetHostNum(session);
		unsigned int hostBits = 0;
		if (hostNum != MAX_PARTY_MEMBERS)
			hostBits = host.registered ? Session_GetUsersAtAddress(session, host.addr) : 1u << hostNum;
		bits |= hostBits;
		session->dyn.voiceConnectivityBits = bits;
	}
	bits |= Session_GetLocalhostUsers(session);
	session->dyn.voiceConnectivityBits = bits;
	const PartyData_s *party = Party_InParty(&g_partyData) ? &g_partyData : &g_lobbyData;
	const char *text = va("%iihear %i", party->partyId, bits);
	const ClientGameState &state = clientGameStates[localClientNum];
	NET_OutOfBandPrint(state.localClientNum == localClientNum ? state.networkID : NS_PACKET, party->currentHost.addr,
		text);
}
#endif
