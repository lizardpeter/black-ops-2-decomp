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
