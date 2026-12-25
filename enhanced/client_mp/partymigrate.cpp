// client_mp/partymigrate.cpp, enhanced: the migration nominee list is bounded and a truncated list is dropped (P0062).
//
// PartyMigrate_ClientRead parses the nominee list a party host sends in its party-state and heartbeat packets.
// P0062 (B0144): the original stores nominees[count] for every set bit with no bound, so a list of 19 or more
// XUIDs writes past the 18-entry (0x90-byte) nominees array into clientState and the following globals; and when
// the message runs out MSG_ReadBit answers -1 for good, so a truncated list writes forever. Here the list is read
// into a stack buffer of 18 entries, a 19th nominee or any overrun of the message drops it before committing
// (nominees stay zeroed), and 0..18 nominees are committed exactly as the original does (18 skips the local XUID
// append, as the original's own count check does). Every well-formed packet behaves as the original.
#define T6_SOURCE "client_mp/partymigrate.cpp"

#include <string.h>

#ifdef T6_STORE
#include "client_mp/party_local.h"
#endif
#include "client_mp/partymigrate.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"

T6_STATIC migrateClientData_t s_migrateClientData T6_AT("", "s_migrateClientData");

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

	unsigned long long received[18] = {};
	int count = 0;
	if (MSG_ReadBit(msg) != 0)
	{
		if (msg->overflowed)  // P0062/B0144: the list starts past the end of the message
			return;
		do
		{
			const unsigned long long xuid = MSG_ReadInt64(msg);
			if (msg->overflowed)  // P0062/B0144: cut inside a nominee
				return;
			received[count++] = xuid;
			const int more = MSG_ReadBit(msg);
			if (msg->overflowed)  // P0062/B0144: cut at the next list bit
				return;
			if (more == 0)
				break;
			if (count >= 18)  // P0062/B0144: a 19th nominee overruns nominees[18]; drop the list
				return;
		} while (true);
	}
	if (count < 18)
		received[count] = ownXuid;
	for (int i = 0; i < 18; ++i)
		s_migrateClientData.nominees[i] = received[i];
}

#ifdef T6_STORE
// 0052F390  client_mp/partymigrate.cpp:986 (inlined in the original): as the original's, for party.cpp's rejoin (P0189)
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
#endif  // T6_STORE
