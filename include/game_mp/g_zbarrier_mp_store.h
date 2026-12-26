// Store builds: the server's barrier definitions and the board data the script commands use.
#pragma once
#ifdef T6_STORE
#include "game/g_script.h"

struct ZBarrierBoard
{
	unsigned char unknown0[0x64];
	unsigned short zombieBoardTearStateName;
	unsigned short zombieBoardTearSubStateName;
	unsigned int numRepsToPullProBoard;
	unsigned char unknown6C[4];
};
static_assert(sizeof(ZBarrierBoard) == 0x70, "ZBarrierBoard");

struct ZBarrierDef
{
	const char *name;
	unsigned char unknown8[0x38 - 8];
	int numBoardsInBarrier;
	unsigned int autoHideOpenPieces;
	unsigned int taunts;
	unsigned int reachThroughAttacks;
	unsigned short zombieTauntAnimState;
	unsigned short zombieReachThroughAnimState;
	int numAttackSlots;
	float attackSpotHorzOffset;
	unsigned char unknown54[4];
	ZBarrierBoard boards[6];
};
static_assert(__builtin_offsetof(ZBarrierDef, numBoardsInBarrier) == 0x38, "ZBarrierDef.numBoardsInBarrier");
static_assert(__builtin_offsetof(ZBarrierDef, taunts) == 0x40, "ZBarrierDef.taunts");
static_assert(__builtin_offsetof(ZBarrierDef, zombieTauntAnimState) == 0x48, "ZBarrierDef.zombieTauntAnimState");
static_assert(__builtin_offsetof(ZBarrierDef, attackSpotHorzOffset) == 0x50, "ZBarrierDef.attackSpotHorzOffset");
static_assert(__builtin_offsetof(ZBarrierDef, boards[0].zombieBoardTearStateName) == 0xBC, "board tear state");
static_assert(__builtin_offsetof(ZBarrierDef, boards[0].numRepsToPullProBoard) == 0xC0, "upgraded board lives");

struct ZBarrierType
{
	unsigned char serverIndex;
	unsigned char clientIndex;
	ZBarrierDef *zbarrierDef;
};
static_assert(__builtin_offsetof(ZBarrierType, zbarrierDef) == 8, "ZBarrierType.zbarrierDef");

static inline gentity_t *BarrierEntity(scr_entref_t entref)
{
	if (entref.classnum)
	{
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, "not an entity");
		return nullptr;
	}
	gentity_t *ent = &g_entities[entref.entnum];
	if (ent->s.eType != ET_ZBARRIER)
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, va("entity %i is not a zbarrier", entref.entnum));
	return ent;
}

int GScr_GetZBarrierPieceIndex(gentity_t *ent);
#endif
