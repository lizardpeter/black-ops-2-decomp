// game_mp/g_scr_main_mp.cpp: entity bounds, visibility and interaction script methods.
#ifdef T6_STORE
#include "game/g_scr_main_store.h"

// 00616B60  g_scr_main_mp.cpp:2349 (1402D2600)
void ScrCmd_SetVisibleToAll(scr_entref_t entref)
{
	GetEntity(entref)->s.clientMask[0] = 0;
}

// 00616B80  g_scr_main_mp.cpp:2362 (1402D2620)
void ScrCmd_SetForceNoCull(scr_entref_t entref)
{
	GetEntity(entref)->s.lerp.eFlags2 |= 0x4000000;
}

// 00616BA0  g_scr_main_mp.cpp:2380 (1402D2640)
void ScrCmd_RemoveForceNoCull(scr_entref_t entref)
{
	GetEntity(entref)->s.lerp.eFlags2 &= ~0x4000000;
}

// 00616BC0  g_scr_main_mp.cpp:2399 (1402D2660)
void ScrCmd_SetInvisibleToAll(scr_entref_t entref)
{
	GetEntity(entref)->s.clientMask[0] = -1;
}

// 00616E20  g_scr_main_mp.cpp:2544 (1402D2A20)
void ScrCmd_AllowTacticalInsertion(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		ent->flags &= ~0x400;
	else
		ent->flags |= 0x400;
}

// 00616E60  g_scr_main_mp.cpp:2573 (1402D2A60)
void ScrCmd_AllowBotTargetting(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		ent->flags &= ~0x20;
	else
		ent->flags |= 0x20;
}

// 00616ED0  g_scr_main_mp.cpp:2783 (1402D2AE0)
void ScrCmd_GetOrigin(scr_entref_t entref)
{
	Scr_AddVector(SCRIPTINSTANCE_SERVER, GetEntity(entref)->currentOrigin);
}

// 00616F30  g_scr_main_mp.cpp:2795 (1402D2B30)
void ScrCmd_GetAngles(scr_entref_t entref)
{
	Scr_AddVector(SCRIPTINSTANCE_SERVER, GetEntity(entref)->currentAngles);
}

// 00616F60  g_scr_main_mp.cpp:2805 (1402D2B50)
void ScrCmd_GetMins(scr_entref_t entref)
{
	Scr_AddVector(SCRIPTINSTANCE_SERVER, GetEntity(entref)->mins);
}

// 00616F90  g_scr_main_mp.cpp:2815 (1402D2B70)
void ScrCmd_GetMaxs(scr_entref_t entref)
{
	Scr_AddVector(SCRIPTINSTANCE_SERVER, GetEntity(entref)->maxs);
}

// 00616FC0  g_scr_main_mp.cpp:2825 (1402D2B90)
void ScrCmd_GetAbsMins(scr_entref_t entref)
{
	Scr_AddVector(SCRIPTINSTANCE_SERVER, GetEntity(entref)->absmin);
}

// 00616FF0  g_scr_main_mp.cpp:2835 (1402D2BB0)
void ScrCmd_GetAbsMaxs(scr_entref_t entref)
{
	Scr_AddVector(SCRIPTINSTANCE_SERVER, GetEntity(entref)->absmax);
}

// 00617140  g_scr_main_mp.cpp:2889 (1402D2CE0)
void ScrCmd_GetEyeApprox(scr_entref_t entref)
{
	vec3_t eye = GetEntity(entref)->currentOrigin;
	eye.v[2] += 40.0f;
	Scr_AddVector(SCRIPTINSTANCE_SERVER, eye);
}

// 00618800  g_scr_main_mp.cpp:3658 (1402D4920)
void ScrCmd_SetMaxHealth(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	int health = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	ent->health = health;
	ent->maxHealth = health;
	if (ent->client)
	{
		ent->client->maxHealth = health;
		ent->client->ps.stats[2] = health;
	}
}

// 00618FA0  g_scr_main_mp.cpp:3960 (1402D5340)
void ScrCmd_MakeUnusable(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->s.eType == ET_VEHICLE)
		ent->spawnflags &= ~1;
	ent->contents &= ~0x200000;
}

// 00618FE0  g_scr_main_mp.cpp:3974 (1402D5370)
void ScrCmd_Show(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	ent->s.lerp.eFlags &= ~EF_INVISIBLE;
	if (ent->client)
		ent->client->ps.eFlags &= ~EF_INVISIBLE;
	ent->s.clientMask[0] = 0;
}

// 00619080  g_scr_main_mp.cpp:4017 (1402D53F0)
void ScrCmd_Ghost(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	ent->s.lerp.eFlags |= EF_INVISIBLE;
	if (ent->client)
		ent->client->ps.eFlags |= EF_INVISIBLE;
}

// 006190B0  g_scr_main_mp.cpp:4033 (1402D5420)
void ScrCmd_GhostInDemo(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	ent->s.lerp.eFlags2 |= 0x20000;
	if (ent->client)
		ent->client->ps.eFlags2 |= 0x20000;
}

// 006190E0  g_scr_main_mp.cpp:4049 (1402D5450)
void ScrCmd_ShowInDemo(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	ent->s.lerp.eFlags2 &= ~0x20000;
	if (ent->client)
		ent->client->ps.eFlags2 &= ~0x20000;
}

// 00619110  g_scr_main_mp.cpp:4072 (1402D5480)
void ScrCmd_LaserOn(scr_entref_t entref)
{
	GetEntity(entref)->s.lerp.eFlags2 |= 0x2000;
}

// 00619130  g_scr_main_mp.cpp:4091 (1402D54A0)
void ScrCmd_LaserOff(scr_entref_t entref)
{
	GetEntity(entref)->s.lerp.eFlags2 &= ~0x2000;
}

// 0061A570  g_scr_main_mp.cpp:5014 (1402D70C0)
void GScr_SetHintLowPriority(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		ent->flags |= 0x200;
	else
		ent->flags &= ~0x200;
}
#endif
