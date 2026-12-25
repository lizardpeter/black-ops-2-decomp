// client_mp/partymigrate.cpp (CoDMPServer_PC: partymigrate.obj)
//
// Host migration. So far the client's read of the nominees from a party state / heartbeat packet.
#define T6_SOURCE "client_mp/partymigrate.cpp"

#include <string.h>

#include "client_mp/partymigrate.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"

T6_STATIC migrateClientData_t s_migrateClientData T6_AT("", "s_migrateClientData");

// 0052FB30  client_mp/partymigrate.cpp:1597 (Store MP 1401EF000, which inlines the low/high words of player)
// Reads the migration nominees carried by a party state or heartbeat packet: a lasthost time (long), then a
// bit-terminated list of 64-bit XUIDs, one per set bit (MSG_ReadBit/MSG_ReadInt64), then the local player's own
// XUID when fewer than 18 were read. The list writes nominees[count] as each XUID is read with no bound, and a
// message that runs out makes MSG_ReadBit answer -1 for good: more than 18 nominees overrun the 0x90-byte
// nominees array (into clientState and beyond), and a truncated list writes entries forever (B0144).
// The enhanced build bounds both (enhanced/client_mp/partymigrate.cpp).
void PartyMigrate_ClientRead(PartyData_s *party, ControllerIndex_t localControllerIndex, msg_t *msg)
{
	(void)localControllerIndex;
	if (party->partyId != 0)
		return;

	unsigned long long ownXuid = 0;
	if (g_partyData.inParty != 0)
		ownXuid = g_partyData.partyMembers[g_partyData.currentHost.hostNum].player;

	s_migrateClientData.lasthostTimeMS = MSG_ReadLong(msg);
	memset(s_migrateClientData.nominees, 0, sizeof(s_migrateClientData.nominees));

	int count = 0;
	if (MSG_ReadBit(msg) != 0)  // B0144: -1 once the message runs out keeps this loop going forever
	{
		do
		{
			s_migrateClientData.nominees[count] = MSG_ReadInt64(msg);  // B0144: unbounded write
			++count;
			if (MSG_ReadBit(msg) == 0)
				break;
		} while (true);
		if (count >= 18)  // the original's own bound, checked only after the writes
			return;
	}
	s_migrateClientData.nominees[count] = ownXuid;
}

#ifdef T6_STORE
#include "client_mp/party_local.h"

extern const dvar_t *partyend_reason;
float MSG_ReadFloat(msg_t *msg);
void Dvar_SetString(const dvar_t *dvar, const char *value);
void UI_OpenMenu(LocalClientNum_t localClientNum, const char *menuName);
void LUI_ClosePopup(LocalClientNum_t localClientNum, const char *menuName);
bool CL_WritePeerToPeerOOBString(SessionData *session, ControllerIndex_t localControllerIndex, ClientNum_t clientNum,
	netsrc_t remoteLocalNetID, const char *string);
int LiveTracker_WriteForAllLocalUsers(int stat, int value);
void Party_Awake(PartyData_s *party, ControllerIndex_t localControllerIndex);
bool Live_CanHostServer(ControllerIndex_t controllerIndex, int players, int *reason);
bool Store_IsUserPenalized(int penalty);  // name made up (140577430): a timed penalty of this kind is still running

T6_STATIC migrateHostData_t s_migrateHostData T6_AT("", "s_migrateHostData");

// 0052FA30  client_mp/partymigrate.cpp:1552 (inlined in PartyHost_HandleHeartbeatAck 1401E6760)
// A client's test packet results. The Store's have a third number.
void PartyMigrate_HostRead(PartyData_s *party, ControllerIndex_t localControllerIndex, msg_t *msg, netadr_t from)
{
	if (party->partyId || !MSG_ReadBit(msg))
		return;
	const ClientNum_t clientNum = Party_FindMember(party, from);
	if (clientNum == INVALID_CLIENT_INDEX)
		return;
	migrateHostPeerResults_t &results = s_migrateHostData.peerResults[clientNum];
	results.receivedPacketCount = MSG_ReadByte(msg);
	results.totalLatencyMS = MSG_ReadShort(msg);
	results.unknown8 = MSG_ReadFloat(msg);
}

// 0052F390  client_mp/partymigrate.cpp:986 (inlined, e.g. PartyClient_HandleReconnect 1401CECB0)
// Migration of the lobby starts, or is over. The party (partyId 1) never migrates.
void Party_SetMigrateActive(PartyData_s *party, bool state)
{
	if (party->partyId)
		return;
	if (state)
	{
		s_migrateClientData.migrateStartMs = Sys_Milliseconds();
		party->migrateData.startTime = Sys_Milliseconds();
		s_migrateClientData.clientState = MIGRATE_ACTIVE;
		return;
	}
	s_migrateClientData.currentNominee = 0;
	s_migrateClientData.clientState = MIGRATE_CLIENT_IDLE;
}

// 0052F360  client_mp/partymigrate.cpp:981 (inlined, e.g. PartyClient_HostTimedOut 1401C7770)
bool PartyMigrate_MigrateActive(PartyData_s *party, ControllerIndex_t localControllerIndex)
{
	(void)localControllerIndex;
	return !party->partyId && (s_migrateClientData.clientState == MIGRATE_ACTIVE ||
		s_migrateClientData.clientState == MIGRATE_BECOMING_HOST);
}

// 00530200  client_mp/partymigrate.cpp:1741 (1401EFDA0)
// The host asks everyone to find a better one.
void PartyMigrate_RequestFindBestHost(PartyData_s *party, ControllerIndex_t localControllerIndex)
{
	if (!PartyMigrate_IsEnabled(party))
		return;
	for (int i = 0; i < MAX_PARTY_MEMBERS; ++i)
	{
		const PartyMember &member = party->partyMembers[i];
		if (member.status > 2 && member.platformAddr.netAddr.type != NA_LOOPBACK)
			CL_WritePeerToPeerOOBString(party->session, party->session->dyn.sessionCreateController, (ClientNum_t)i,
				member.platformAddr.netAddr.localNetID, va("%ifindbest", party->partyId));
	}
	Party_SetMigrateActive(party, true);
}

// 0052F1F0  client_mp/partymigrate.cpp:679 (1401ECE40)
// The new host may not be able to host after all (penalized, a strict NAT, too little bandwidth): then the lobby ends.
// Otherwise its snapshot number goes up, which tells the members of the new host's state.
void PartyMigrate_CheckBeforeContinuingToHost(PartyData_s *party)
{
	if (!party->areWeHost)
		return;
	const int slots = Session_PublicSlots(party->session) + Session_PrivateSlots(party->session);
	int reason = 0;
	if (!Store_IsUserPenalized(12) && Live_CanHostServer(CONTROLLER_INDEX_0, slots, &reason))
	{
		party->migrateData.indexBits = (party->migrateData.indexBits + 1) % 4;
		PartyHost_GamestateChanged(party, "CheckBeforeContinuingToHost");
		return;
	}
	const LocalClientNum_t localClientNum = Com_LocalClients_GetPrimary();
	Party_StopParty(party, false);
	if (!party->partyId)
		Party_Awake(&g_partyData, g_partyData.session->dyn.sessionCreateController);
	LiveTracker_WriteForAllLocalUsers(57, 1);  // TRACKER_LOBBY_MIGRATION_FAIL_CANNOT_HOST
	Dvar_SetString(partyend_reason, "@MENU_NOGOODHOST");
	LUI_ClosePopup(localClientNum, "popup_xboxlive_lobbyended");
	UI_OpenMenu(localClientNum, "popup_xboxlive_partyended");
}

extern const dvar_t *party_dedicatedOnly;
extern const dvar_t *partymigrate_disabled;

// 0052EC20  client_mp/partymigrate.cpp:257 (1401EC610): in a public match's game lobby
bool PartyMigrate_IsEnabled(PartyData_s *party)
{
	return Com_SessionMode_IsPublicOnlineGame() && party->partyId != 1 && !Store_DvarGetBool(party_dedicatedOnly) &&
		!Store_DvarGetBool(partymigrate_disabled);
}
#endif
