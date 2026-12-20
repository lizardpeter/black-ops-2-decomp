// physics/destructible.cpp (CoDMPServer_PC: destructible.obj)
#define T6_SOURCE "physics/destructible.cpp"

#include "physics/destructible.h"

// 007C75D0  physics/destructible.cpp:3458
// The destructible game-state list: entity id (short, 0x3ff terminates), piece count (byte), then that many signed
// short health values per entry. The server's asserts are compiled in, but the reader itself bounds neither the
// entry count nor the byte count and does not stop when MSG_ReadShort/MSG_ReadByte overflow (B0146). The enhanced
// build parses into a temporary in-range array and drops the list on any out-of-range value or overrun (P0064).
void Destructible_ReadGameState(msg_t &msg, LocalClientNum_t localClientNum)
{
	s_num_destructible_gamestates[localClientNum] = 0;
	int entityId = MSG_ReadShort(&msg);
	while (entityId != 0x3ff)
	{
		const int numPieces = MSG_ReadByte(&msg);
		const int index = s_num_destructible_gamestates[localClientNum];
		s_destructible_gamestates[localClientNum][index].entityNum = (short)entityId;
		s_destructible_gamestates[localClientNum][index].numPieces = (unsigned char)numPieces;
		if (numPieces > 0)
		{
			short *health = s_destructible_gamestates[localClientNum][index].health;
			int remaining = numPieces;
			do
			{
				*health++ = (short)MSG_ReadShort(&msg);
				--remaining;
			} while (remaining != 0);
		}
		s_num_destructible_gamestates[localClientNum] = index + 1;
		entityId = MSG_ReadShort(&msg);
	}
}
