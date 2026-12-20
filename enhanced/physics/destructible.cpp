// physics/destructible.cpp, enhanced: Destructible_ReadGameState bounds the list and drops malformed/truncated input
// (P0064/B0146). The original writes s_destructible_gamestates[lc][count] with count unbounded (32 entries),
// health[0..numPieces-1] with numPieces up to 255 (32 fit), and loops forever on MSG_ReadShort's -1 after a cut
// message. Here a list with a 33rd entry, numPieces > 32 or any message overrun is dropped: the count stays 0, no
// table bytes are written, the message is marked overflowed and the reader returns.
#define T6_SOURCE "physics/destructible.cpp"

#include "physics/destructible.h"

void Destructible_ReadGameState(msg_t &msg, LocalClientNum_t localClientNum)
{
	if ((unsigned int)localClientNum >= MAX_LOCAL_CLIENTS)
	{
		msg.overflowed = 1;
		return;
	}
	s_num_destructible_gamestates[localClientNum] = 0;
	if (msg.overflowed)
		return;
	destructible_gamestate parsed[32];
	int parsedCount = 0;
	int entityId = MSG_ReadShort(&msg);
	if (msg.overflowed)
		return;
	while (entityId != 0x3ff)
	{
		if (parsedCount >= 32 || msg.overflowed)
		{
			msg.overflowed = 1;
			return;
		}
		const int numPieces = MSG_ReadByte(&msg);
		if (msg.overflowed || numPieces < 0 || numPieces > 32)
		{
			msg.overflowed = 1;
			return;
		}
		parsed[parsedCount].entityNum = (short)entityId;
		parsed[parsedCount].numPieces = (unsigned char)numPieces;
		for (int i = 0; i < numPieces; ++i)
		{
			const int health = MSG_ReadShort(&msg);
			if (msg.overflowed)
				return;
			parsed[parsedCount].health[i] = (short)health;
		}
		++parsedCount;
		entityId = MSG_ReadShort(&msg);
		if (msg.overflowed)
			return;
	}
	destructible_gamestate *table = &s_destructible_gamestates[localClientNum][0];
	for (int i = 0; i < parsedCount; ++i)
	{
		table[i].entityNum = parsed[i].entityNum;
		table[i].numPieces = parsed[i].numPieces;
		for (int j = 0; j < parsed[i].numPieces; ++j)
			table[i].health[j] = parsed[i].health[j];
	}
	s_num_destructible_gamestates[localClientNum] = parsedCount;
}
