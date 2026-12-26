// game_mp/g_scr_main_mp.cpp, Store build: the six boards of a zombie barrier.
#ifdef T6_STORE
#include "game/g_script.h"
#include "game_mp/g_zbarrier_mp_store.h"

static const ZBarrierDef *BarrierDef(const gentity_t *ent)
{
	return level.zbarrierTypes[ent->s.lerp.u.zbarrier.barrierTypeIndex]->zbarrierDef;
}

// 1402F3C50: name made up. Inlined on the server, for instance in GScr_GetZBarrierPieceState.
int GScr_GetZBarrierPieceIndex(gentity_t *ent)
{
	int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (index < 0 || index >= BarrierDef(ent)->numBoardsInBarrier)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0,
		               va("This ZBarrier type has pieces in the range 0 to %i - %i is out of range.\n",
		                  BarrierDef(ent)->numBoardsInBarrier - 1, index));
		return 0;
	}
	return index;
}

static unsigned char &BoardFlags(scr_entref_t entref)
{
	gentity_t *ent = BarrierEntity(entref);
	return ent->s.lerp.u.zbarrier.pieces[GScr_GetZBarrierPieceIndex(ent)].flags;
}

static const ZBarrierBoard &BarrierBoard(scr_entref_t entref)
{
	gentity_t *ent = BarrierEntity(entref);
	int index = GScr_GetZBarrierPieceIndex(ent);
	return BarrierDef(ent)->boards[index];
}

// 0062CA40  g_scr_main_mp.cpp:19453 (1402F3B60)
void GScr_GetNumZBarrierPieces(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, BarrierDef(BarrierEntity(entref))->numBoardsInBarrier);
}

// 0062CAE0  g_scr_main_mp.cpp:19485 (1402F3CE0)
void GScr_GetZBarrierPieceState(scr_entref_t entref)
{
	gentity_t *ent = BarrierEntity(entref);
	int index = GScr_GetZBarrierPieceIndex(ent);
	unsigned short name = scr_const._;
	switch (ent->zbarrier.pieces[index].state)
	{
	case 0: name = scr_const.closed; break;
	case 1: name = scr_const.opening; break;
	case 2: name = scr_const.open; break;
	case 3: name = scr_const.closing; break;
	case 4: name = scr_const.targetted_by_zombie; break;
	}
	Scr_AddConstString(SCRIPTINSTANCE_SERVER, name);
}

// 0062CE10  g_scr_main_mp.cpp:19584 (1402F3F70)
void GScr_IsZBarrierOpen(scr_entref_t entref)
{
	gentity_t *ent = BarrierEntity(entref);
	int count = BarrierDef(ent)->numBoardsInBarrier;
	for (int i = 0; i < count; ++i)
	{
		unsigned char state = ent->zbarrier.pieces[i].state;
		if (state != 2)
		{
			Scr_AddBool(SCRIPTINSTANCE_SERVER, 0);
			return;
		}
	}
	Scr_AddBool(SCRIPTINSTANCE_SERVER, 1);
}

// 0062CEF0  g_scr_main_mp.cpp:19615 (1402F4090)
void GScr_IsZBarrierClosed(scr_entref_t entref)
{
	gentity_t *ent = BarrierEntity(entref);
	int count = BarrierDef(ent)->numBoardsInBarrier;
	for (int i = 0; i < count; ++i)
	{
		unsigned char state = ent->zbarrier.pieces[i].state;
		if (state != 0 && state != 4)
		{
			Scr_AddBool(SCRIPTINSTANCE_SERVER, 0);
			return;
		}
	}
	Scr_AddBool(SCRIPTINSTANCE_SERVER, 1);
}

// 0062D0F0  g_scr_main_mp.cpp:19682 (1402F4300)
void GScr_HideZBarrierPiece(scr_entref_t entref)
{
	BoardFlags(entref) |= 8;
}

// 0062D1D0  g_scr_main_mp.cpp:19703 (1402F43B0)
void GScr_ShowZBarrierPiece(scr_entref_t entref)
{
	BoardFlags(entref) &= ~8;
}

// 0062D2B0  g_scr_main_mp.cpp:19724 (1402F4460)
void GScr_ZBarrierPieceUseDefaultModel(scr_entref_t entref)
{
	BoardFlags(entref) &= ~3;
}

// 0062D390  g_scr_main_mp.cpp:19745 (1402F4510)
void GScr_ZBarrierPieceUseAlternateModel(scr_entref_t entref)
{
	unsigned char &flags = BoardFlags(entref);
	flags = (flags & ~3) | 1;
}

// 0062D470  g_scr_main_mp.cpp:19767 (1402F45C0)
void GScr_ZBarrierPieceUseBoxRiseLogic(scr_entref_t entref)
{
	BoardFlags(entref) |= 0x10;
}

// 0062D550  g_scr_main_mp.cpp:19788 (1402F4670)
void GScr_ZBarrierPieceUseUpgradedModel(scr_entref_t entref)
{
	unsigned char &flags = BoardFlags(entref);
	flags = (flags & ~3) | 2;
}

// 0062D630  g_scr_main_mp.cpp:19811 (1402F4720)
void GScr_GetUpgradedPieceNumLives(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, BarrierBoard(entref).numRepsToPullProBoard);
}

// 0062D730  g_scr_main_mp.cpp:19832 (1402F4820)
void GScr_GetZBarrierPieceIndicesInState(scr_entref_t entref)
{
	gentity_t *ent = BarrierEntity(entref);
	unsigned short name = Scr_GetConstLowercaseString(SCRIPTINSTANCE_SERVER, 0);
	unsigned char state;
	if (name == scr_const.open)
		state = 2;
	else if (name == scr_const.closed)
		state = 0;
	else if (name == scr_const.targetted_by_zombie)
		state = 4;
	else if (name == scr_const.opening)
		state = 1;
	else if (name == scr_const.closing)
		state = 3;
	else
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "Unknown state for ZBarrier piece.");
		return;
	}

	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	int count = BarrierDef(ent)->numBoardsInBarrier;
	for (int i = 0; i < count; ++i)
	{
		if (ent->zbarrier.pieces[i].state == state)
		{
			Scr_AddInt(SCRIPTINSTANCE_SERVER, i);
			Scr_AddArray(SCRIPTINSTANCE_SERVER);
		}
	}
}

// 0062DA50  g_scr_main_mp.cpp:19947 (1402F4BE0)
void GScr_GetZBarrierPieceAnimState(scr_entref_t entref)
{
	Scr_AddConstString(SCRIPTINSTANCE_SERVER, BarrierBoard(entref).zombieBoardTearStateName);
}

// 0062DB50  g_scr_main_mp.cpp:19968 (1402F4CA0)
void GScr_GetZBarrierPieceAnimSubState(scr_entref_t entref)
{
	Scr_AddConstString(SCRIPTINSTANCE_SERVER, BarrierBoard(entref).zombieBoardTearSubStateName);
}

// 0062DC50  g_scr_main_mp.cpp:19988 (1402F4D60)
void GScr_ZBarrierSupportsZombieTaunts(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, BarrierDef(BarrierEntity(entref))->taunts == 1);
}

// 0062DD00  g_scr_main_mp.cpp:20006 (1402F4E60)
void GScr_ZBarrierSupportsZombieReachThroughAttacks(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, BarrierDef(BarrierEntity(entref))->reachThroughAttacks == 1);
}

// 0062DDB0  g_scr_main_mp.cpp:20024 (1402F4F60)
void GScr_GetZBarrierTauntAnimState(scr_entref_t entref)
{
	Scr_AddConstString(SCRIPTINSTANCE_SERVER, BarrierDef(BarrierEntity(entref))->zombieTauntAnimState);
}

// 0062DE50  g_scr_main_mp.cpp:20042 (1402F5010)
void GScr_GetZBarrierReachThroughAttackAnimState(scr_entref_t entref)
{
	Scr_AddConstString(SCRIPTINSTANCE_SERVER, BarrierDef(BarrierEntity(entref))->zombieReachThroughAnimState);
}

// 0062DEF0  g_scr_main_mp.cpp:20060 (1402F50C0)
void GScr_GetZBarrierNumAttackSlots(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, BarrierDef(BarrierEntity(entref))->numAttackSlots);
}

// 0062DF90  g_scr_main_mp.cpp:20078 (1402F51B0)
void GScr_GetZBarrierAttackSlotHorzOffset(scr_entref_t entref)
{
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, BarrierDef(BarrierEntity(entref))->attackSpotHorzOffset);
}
#endif
