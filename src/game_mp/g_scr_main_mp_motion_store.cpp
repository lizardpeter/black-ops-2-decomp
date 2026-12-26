// game_mp/g_scr_main_mp.cpp: spatial queries, shot vectors and trajectories.
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "game_mp/g_weapon_parms_store.h"

void G_GetEntityBoundsPoint(const gentity_t *ent, float x, float y, float z, vec3_t &point);
void BG_EvaluateTrajectory(const trajectory_t *tr, int atTime, vec3_t &result);
void G_CalcMuzzlePoints(const gentity_t *ent, weaponParms *wp, int shotCount);
int G_PredictMissile(gentity_t *ent, int duration, vec3_t &landPos, int allowBounce, int *timeAtRest);

static_assert(__builtin_offsetof(playerState_s, velocity) == 0x34, "playerState_s.velocity");
static_assert(__builtin_offsetof(gentity_t, sentient) == 0x168, "gentity_t.sentient");
static_assert(__builtin_offsetof(gentity_t, s.weapon) == 0xE4, "entityState_s.weapon");

// 0066BFF0  game/g_weapon.cpp:49 (inlined)
static void Weapon_SetWeaponParamsWeapon(weaponParms *wp, Weapon weapon)
{
	wp->weapon = weapon;
	wp->weapVariantDef = BG_GetWeaponVariantDef(weapon);
	wp->weapDef = wp->weapVariantDef->weapDef;
}

// 00617020  g_scr_main_mp.cpp:2857 (1402D2BD0)
void ScrCmd_GetPointInBounds(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	float x = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	float y = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	float z = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2);
	vec3_t point;
	G_GetEntityBoundsPoint(entity, x, y, z, point);
	Scr_AddVector(SCRIPTINSTANCE_SERVER, point);
}

// 00618CE0  g_scr_main_mp.cpp:3803 (1402D4DC0)
void ScrCmd_GetVelocity(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	vec3_t velocity;
	if (entity->sentient)
	{
		const gentity_t *ent = entity->sentient->ent;
		if (ent->actor)
			velocity = ent->actor->Physics.vVelocity;
		else if (ent->vehicle)
			velocity = ent->vehicle->phys.vel;
		else
			velocity = ent->client->ps.velocity;
	}
	else if (entity->vehicle)
		velocity = entity->vehicle->phys.vel;
	else if (entity->client)
		velocity = entity->client->ps.velocity;
	else
		velocity = entity->s.lerp.pos.trDelta;
	Scr_AddVector(SCRIPTINSTANCE_SERVER, velocity);
}

// 0061E7F0  g_scr_main_mp.cpp:8386 (1402DE980)
void GScr_ShootUp(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	float speed = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	trajectory_t &pos = entity->s.lerp.pos;
	pos.trTime = level.time;
	pos.trDuration = 1000000;
	pos.trBase = entity->currentOrigin;
	pos.trDelta = {{0.0f, 0.0f, speed}};
	pos.trType = 6;  // TR_GRAVITY
	BG_EvaluateTrajectory(&pos, level.time, entity->currentOrigin);
}

// 006228F0  g_scr_main_mp.cpp:10555 (1402E3EA0)
void GScr_GetWeaponForwardDir(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	weaponParms wp;
	Weapon_SetWeaponParamsWeapon(&wp, entity->s.weapon);
	G_CalcMuzzlePoints(entity, &wp, 1);
	Scr_AddVector(SCRIPTINSTANCE_SERVER, wp.forward);
}

// 00622950  g_scr_main_mp.cpp:10564 (1402E3F00)
void GScr_GetWeaponMuzzlePoint(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	weaponParms wp;
	Weapon_SetWeaponParamsWeapon(&wp, entity->s.weapon);
	G_CalcMuzzlePoints(entity, &wp, 1);
	Scr_AddVector(SCRIPTINSTANCE_SERVER, wp.muzzleTrace);
}

// 006282E0  g_scr_main_mp.cpp:15661 (1402ED6F0)
void GScr_PredictGrenade(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	vec3_t landPos;
	int timeAtRest;
	// The Store specializes the callee for the server's 3000 ms duration with bounces enabled.
	if (!G_PredictMissile(entity, 3000, landPos, 1, &timeAtRest))
		landPos = {{0.0f, 0.0f, 0.0f}};
	Scr_AddVector(SCRIPTINSTANCE_SERVER, landPos);
}

// 0062BA00  g_scr_main_mp.cpp:18598 (1402F25C0)
void GScr_IsOnGround(scr_entref_t entref)
{
	gentity_t *entity = GetEntity(entref);
	bool worldOnly = Scr_GetNumParam(SCRIPTINSTANCE_SERVER) && Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	int ground = entity->s.groundEntityNum;
	if (entity->client)
	{
		const playerState_s &ps = entity->client->ps;
		if (ps.eFlags & 0x4300)
		{
			Scr_AddInt(SCRIPTINSTANCE_SERVER, 1);
			return;
		}
		ground = ps.groundEntityNum;
	}
	Scr_AddInt(SCRIPTINSTANCE_SERVER, ground == 1022 || (!worldOnly && ground != 1023));
}
#endif
