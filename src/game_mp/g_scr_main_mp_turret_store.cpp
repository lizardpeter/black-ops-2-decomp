// game_mp/g_scr_main_mp.cpp, Store build: turret controls, targeting and movement limits.
#ifdef T6_STORE
#include "game_mp/g_turret_store.h"

// The pitch and arc methods use a different error message.
static TurretInfo *TurretAngles(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->pTurretInfo)
		SCR_ERROR("entity is not a turret");
	return ent->pTurretInfo;
}

// 00615E30  g_scr_main_mp.cpp:1694 (1402D17D0)
void GScr_SetTurretCarried(scr_entref_t entref)
{
	gentity_t *ent = TurretEntity(entref);
	int &flags = ent->s.lerp.u.turret.flags;
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		flags |= 8;
	else
		flags = (flags & ~8) | 0x20;
}

// 00615E90  g_scr_main_mp.cpp:1717 (1402D1860)
void GScr_SetTurretMinimapVisible(scr_entref_t entref)
{
	gentity_t *ent = TurretEntity(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		ent->s.lerp.eFlags |= 0x400000;
	else
		ent->s.lerp.eFlags &= ~0x400000;
}

// 006191F0  g_scr_main_mp.cpp:4153 (1402D5610)
void GScr_StartFiring(scr_entref_t entref)
{
	TurretEntity(entref)->pTurretInfo->flags |= 4;
}

// 00619270  g_scr_main_mp.cpp:4179 (1402D5690)
void GScr_StopFiring(scr_entref_t entref)
{
	TurretEntity(entref)->pTurretInfo->flags &= ~4;
}

// 00619360  g_scr_main_mp.cpp:4230 (1402D57C0)
void GScr_StopShootTurret(scr_entref_t entref)
{
	TurretEntity(entref)->s.lerp.eFlags &= ~0x40;
}

// 006194A0  g_scr_main_mp.cpp:4300 (1402D5960)
void GScr_GetTurretOwner(scr_entref_t entref)
{
	gentity_t *ent = TurretEntity(entref);
	if (ent->active)
		Scr_AddEntity(&g_entities[ent->ownerNum.number ? ent->ownerNum.number - 1 : ENTITYNUM_NONE]);
}

// 00619570  g_scr_main_mp.cpp:4323 (1402D5A20)
void GScr_SetTargetEntity(scr_entref_t entref)
{
	TurretInfo *turret = TurretEntity(entref)->pTurretInfo;
	turret->manualTarget.setEnt(Scr_GetEntity(0));
}

// 00619600  g_scr_main_mp.cpp:4346 (1402D5B00)
void GScr_GetTurretArcLimits(scr_entref_t entref)
{
	gentity_t *ent = TurretEntity(entref);
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, ent->pTurretInfo->arcmin[0]);
	Scr_AddArrayStringIndexed(SCRIPTINSTANCE_SERVER, scr_const.arc_min_pitch);
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, ent->pTurretInfo->arcmin[1]);
	Scr_AddArrayStringIndexed(SCRIPTINSTANCE_SERVER, scr_const.arc_min_yaw);
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, ent->pTurretInfo->arcmax[0]);
	Scr_AddArrayStringIndexed(SCRIPTINSTANCE_SERVER, scr_const.arc_max_pitch);
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, ent->pTurretInfo->arcmax[1]);
	Scr_AddArrayStringIndexed(SCRIPTINSTANCE_SERVER, scr_const.arc_max_yaw);
}

// 00619730  g_scr_main_mp.cpp:4382 (1402D5CE0)
void GScr_SetAiSpread(scr_entref_t entref)
{
	TurretInfo *turret = TurretEntity(entref)->pTurretInfo;
	turret->aiSpread = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
}

// 006197C0  g_scr_main_mp.cpp:4407 (1402D5D60)
void GScr_SetPlayerSpread(scr_entref_t entref)
{
	TurretInfo *turret = TurretEntity(entref)->pTurretInfo;
	turret->playerSpread = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
}

// 00619990  g_scr_main_mp.cpp:4475 (1402D5F00)
void GScr_SetSuppressionTime(scr_entref_t entref)
{
	TurretInfo *turret = TurretEntity(entref)->pTurretInfo;
	float time = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0) * 1000.0f;
	turret->suppressTime = _mm_cvttss_si32(_mm_set_ss(time));
}

// 00619A30  g_scr_main_mp.cpp:4499 (1402D5F90)
void GScr_ClearTargetEntity(scr_entref_t entref)
{
	TurretEntity(entref)->pTurretInfo->manualTarget.setEnt(nullptr);
}

// 0062F880  g_scr_main_mp.cpp:4524 (1402D6010)
void GScr_SetTurretTeam(scr_entref_t entref)
{
	gentity_t *ent = TurretEntity(entref);
	ent->s.lerp.teamAndOwnerIndex &= ~0xF;
	int team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	ent->pTurretInfo->eTeam = team;
	ent->s.lerp.teamAndOwnerIndex |= team;
}

// 00619AC0  g_scr_main_mp.cpp:4554 (1402D60B0)
void GScr_SetTurretIgnoreGoals(scr_entref_t entref)
{
	TurretInfo *turret = TurretEntity(entref)->pTurretInfo;
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		turret->flags |= 0x2000;
	else
		turret->flags &= ~0x2000;
}

// 00619B60  g_scr_main_mp.cpp:4584 (1402D6140)
void GScr_MakeTurretUsable(scr_entref_t entref)
{
	TurretEntity(entref)->pTurretInfo->flags |= 0x1000;
}

// 00619BF0  g_scr_main_mp.cpp:4607 (1402D61D0)
void GScr_MakeTurretUnusable(scr_entref_t entref)
{
	TurretEntity(entref)->pTurretInfo->flags &= ~0x1000;
}

// 00619C90  g_scr_main_mp.cpp:4647 (1402D6260)
void GScr_GetTurretTarget(scr_entref_t entref)
{
	TurretInfo *turret = TurretEntity(entref)->pTurretInfo;
	if (turret->target.number && (turret->flags & 0x40))
		Scr_AddEntity(&g_entities[turret->target.number - 1]);
}

// 0061CD10  g_scr_main_mp.cpp:7155 (1402DB730)
void GScr_SetDefaultDropPitch(scr_entref_t entref)
{
	TurretInfo *turret = TurretAngles(entref);
	turret->dropPitch = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
}

// 0061CD70  g_scr_main_mp.cpp:7186 (1402DB790)
void GScr_SetScanningPitch(scr_entref_t entref)
{
	TurretInfo *turret = TurretAngles(entref);
	turret->scanningPitch = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
}

// 00622F60  g_scr_main_mp.cpp:10733 (1402E44E0)
void GScr_SetRightArc(scr_entref_t entref)
{
	TurretInfo *turret = TurretAngles(entref);
	float angle = -Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	turret->arcmin[1] = angle > 0.0f ? 0.0f : angle;
}

// 00622FC0  g_scr_main_mp.cpp:10750 (1402E4540)
void GScr_SetLeftArc(scr_entref_t entref)
{
	TurretInfo *turret = TurretAngles(entref);
	float angle = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	turret->arcmax[1] = angle >= 0.0f ? angle : 0.0f;
}

// 00623010  g_scr_main_mp.cpp:10767 (1402E45A0)
void GScr_SetTopArc(scr_entref_t entref)
{
	TurretInfo *turret = TurretAngles(entref);
	float angle = -Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	turret->arcmin[0] = angle > 0.0f ? 0.0f : angle;
}

// 00623070  g_scr_main_mp.cpp:10784 (1402E4600)
void GScr_SetBottomArc(scr_entref_t entref)
{
	TurretInfo *turret = TurretAngles(entref);
	float angle = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	turret->arcmax[0] = angle >= 0.0f ? angle : 0.0f;
}
#endif
