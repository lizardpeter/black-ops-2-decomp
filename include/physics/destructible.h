// physics/destructible.cpp: the destructible game-state reader and its tables.
#pragma once

#include "qcommon/qcommon.h"

// physics/destructible.cpp's per-client game state (the server PDB's layout; the Store inlines the same reader in
// CL_ParseGamestate). One local client, 32 entries, 0x44 bytes each.
struct destructible_gamestate
{
	unsigned char localClientNum;
	unsigned char numPieces;
	short entityNum;
	short health[32];
};
static_assert(sizeof(destructible_gamestate) == 0x44, "destructible_gamestate");
static_assert(__builtin_offsetof(destructible_gamestate, numPieces) == 0x1, "destructible_gamestate.numPieces");
static_assert(__builtin_offsetof(destructible_gamestate, entityNum) == 0x2, "destructible_gamestate.entityNum");
static_assert(__builtin_offsetof(destructible_gamestate, health) == 0x4, "destructible_gamestate.health");

extern destructible_gamestate s_destructible_gamestates[1][32];  // server 07B1BCE0
extern int s_num_destructible_gamestates[1];                     // server 07B4067C

void Destructible_ReadGameState(msg_t &msg, LocalClientNum_t localClientNum);
