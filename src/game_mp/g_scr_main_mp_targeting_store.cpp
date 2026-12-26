// game_mp/g_scr_main_mp.cpp: turret state, ownership and missile control.
#ifdef T6_STORE
#include "game_mp/g_turret_store.h"

void turret_shoot_internal(gentity_t *entity, gentity_t *owner);
static_assert(__builtin_offsetof(TurretInfo, state) == 4, "TurretInfo.state");
static_assert(__builtin_offsetof(entityState_s, lerp.u.turret.ownerNum) == 0x60, "turret.ownerNum");
static_assert(__builtin_offsetof(entityState_s, lerp.teamAndOwnerIndex) == 0x7A, "lerp.teamAndOwnerIndex");
static_assert(__builtin_offsetof(scr_const_t, rocket) == 0xCC, "scr_const.rocket");

// name made up: the owner index is relative to level.clients. The low four team bits survive.
static void SetScriptOwner(gentity_t *entity, bool turret)
{
	if (entity->s.eType == ET_PLAYER || entity->s.eType == ET_ACTOR)
		SCR_ERROR("SetOwner can not be used for players or actors");
	const gentity_t *owner = Scr_GetEntity(0);
	int index = static_cast<int>(owner->client - level.clients);
	short &packed = entity->s.lerp.teamAndOwnerIndex;
	packed = static_cast<short>((packed & 15) | (static_cast<unsigned>(index) << 4));
	if (turret)
	{
		entity->s.lerp.u.turret.ownerNum = index;
		entity->s.otherEntityNum = static_cast<short>(owner->s.number);
	}
}

// 006192F0  g_scr_main_mp.cpp:4207 (1402D5710)
void GScr_ShootTurret(scr_entref_t entref)
{
	gentity_t *entity = TurretEntity(entref);
	int owner = entity->ownerNum.number ? entity->ownerNum.number - 1 : ENTITYNUM_NONE;
	turret_shoot_internal(entity, &g_entities[owner]);
}

// 0061A7C0  g_scr_main_mp.cpp:5147 (1402D7620)
void GScr_MissileSetTarget(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	gentity_t *target = Scr_GetType(SCRIPTINSTANCE_SERVER, 0) == VAR_UNDEFINED ? nullptr : Scr_GetEntity(0);
	if (entity->classname != scr_const.rocket)
		SCR_ERROR(va("Entity %i is not a rocket\n", entity->s.number));
	entity->missileTargetEnt.setEnt(target);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, entity->missile.targetOffset);
	else
		entity->missile.targetOffset = {{0.0f, 0.0f, 0.0f}};
}

// 0061E720  g_scr_main_mp.cpp:8339 (1402DE7B0)
void GScr_IsFiringTurret(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, TurretEntity(entref)->pTurretInfo->state != 0);
}

// 0061E780  g_scr_main_mp.cpp:8360 (1402DE880)
void GScr_IsTurretLockedOn(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, TurretEntity(entref)->pTurretInfo->state == 1);
}

// 00627100  g_scr_main_mp.cpp:14558 (1402EB820)
void GScr_ResetMissileDetonationTime(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	if (entity->s.eType != ET_MISSILE || isWeaponNone(entity->s.weapon))
		return;
	int delay;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
	{
		float seconds = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
		delay = _mm_cvtt_ss2si(_mm_set_ss(seconds * 1000.0f));
	}
	else
	{
		const WeaponDef *def = BG_GetWeaponDef(entity->s.weapon);
		if (!def || !def->timedDetonation)
			return;
		unsigned owner = entity->ownerNum.number;
		delay = owner && g_entities[owner - 1].client ? def->fuseTime : def->aiFuseTime;
	}
	entity->nextthink = static_cast<int>(static_cast<unsigned>(level.time) + delay);
}

// 00630420  g_scr_main_mp.cpp:14630 (1402EB9C0)
void GScr_SetOwner(scr_entref_t entref)
{
	SetScriptOwner(GetEntity(entref), false);
}

// 00630630  g_scr_main_mp.cpp:14728 (1402EBC30)
void GScr_SetTurretOwner(scr_entref_t entref)
{
	SetScriptOwner(GetEntity(entref), true);
}
#endif
