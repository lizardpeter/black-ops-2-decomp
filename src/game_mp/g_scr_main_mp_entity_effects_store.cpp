// game_mp/g_scr_main_mp.cpp, Store build: script methods for players and other entities.
#ifdef T6_STORE
#include "game/g_script_args_store.h"

#ifdef T6_STORE_ZM
extern float g_per_ent_anim_rate[62];
#endif

static_assert(__builtin_offsetof(scr_const_t, trigger_damage) == 0x13E, "scr_const.trigger_damage");

static gentity_t *DamageTrigger(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (ent->classname != scr_const.trigger_damage)
		SCR_ERROR("Currently on supported on damage triggers");
	return ent;
}

static gentity_t *AimAssistEntity(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->r.bmodel && !ent->actor && !ent->vehicle)
		SCR_ERROR("Currently only supported on entities with brush models or actors");
	return ent;
}

static gclient_t *EffectClient(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("USAGE: Must be called on a client\n");
	return ent->client;
}

static int MovementFlags(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (!ent->client)
		SCR_ERROR("setstat: entity must be a player entity");
	return ent->client->ps.pm_flags;
}

enum
{
	TR_INTERPOLATE = 1,
	TR_GRAVITY = 6,
	TR_RAGDOLL = 12,
	TR_RAGDOLL_GRAVITY = 13,
	TR_RAGDOLL_INTERPOLATE = 14,
};

static unsigned char RagdollTrajectory(unsigned char type)
{
	if (type == TR_INTERPOLATE)
		return TR_RAGDOLL_INTERPOLATE;
	if (type == TR_GRAVITY)
		return TR_RAGDOLL_GRAVITY;
	return TR_RAGDOLL;
}

// 00616610  g_scr_main_mp.cpp:2124 (1402D2110)
void Scr_SetPlayerCollision(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
	{
		ent->s.lerp.eFlags2 &= ~0x1000000;
		if (ent->client)
			ent->client->ps.eFlags2 &= ~0x1000000;
	}
	else
	{
		ent->s.lerp.eFlags2 |= 0x1000000;
		if (ent->client)
			ent->client->ps.eFlags2 |= 0x1000000;
	}
}

// 006167D0  g_scr_main_mp.cpp:2174 (1402D2210)
void ScrCmd_GetMoveSpeedScale(scr_entref_t entref)
{
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, GetPlayerEntity(entref)->client->moveSpeedScaleMultiplier);
}

// 006169F0  g_scr_main_mp.cpp:2293 (1402D2480)
void ScrCmd_GetCentroid(scr_entref_t entref)
{
	vec3_t centroid;
	G_EntityCentroid(GetEntity(entref), centroid);
	Scr_AddVector(SCRIPTINSTANCE_SERVER, centroid);
}

// 0061A6A0  g_scr_main_mp.cpp:5103 (1402D7430)
void GScr_IsMartyrdomGrenade(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (GetEntity(entref)->flags & 0x8000) != 0);
}

// 0061A6D0  g_scr_main_mp.cpp:5110 (1402D74A0)
void GScr_GetEntityNumber(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, GetEntity(entref)->s.number);
}

// 0061A6F0  g_scr_main_mp.cpp:5118 (1402D7500)
void GScr_GetEntityType(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, GetEntity(entref)->s.eType);
}

// 0061A720  g_scr_main_mp.cpp:5126 (1402D7560)
void GScr_EnableGrenadeTouchDamage(scr_entref_t entref)
{
	DamageTrigger(entref)->flags |= 0x4000;
}

// 0061A770  g_scr_main_mp.cpp:5136 (1402D75C0)
void GScr_DisableGrenadeTouchDamage(scr_entref_t entref)
{
	DamageTrigger(entref)->flags &= ~0x4000;
}

// 0061A920  g_scr_main_mp.cpp:5191 (1402D7800)
void GScr_EnableAimAssist(scr_entref_t entref)
{
	AimAssistEntity(entref)->s.lerp.eFlags |= 0x800;
}

// 0061A970  g_scr_main_mp.cpp:5204 (1402D7870)
void GScr_DisableAimAssist(scr_entref_t entref)
{
	AimAssistEntity(entref)->s.lerp.eFlags &= ~0x800;
}

// 0061E100  g_scr_main_mp.cpp:7979 (1402DDB80)
void GScr_IsInSecondChance(scr_entref_t entref)
{
	// B1007: the original assumes the entity has a client.
	int clientNum = GetEntity(entref)->client->ps.clientNum;
	Scr_AddInt(SCRIPTINSTANCE_SERVER, level.clients[clientNum].needsRevive);
}

// 0061E460  g_scr_main_mp.cpp:8211 (1402DE360)
void GScr_StartTanning(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	int &flags = ent->client ? ent->client->ps.eFlags2 : ent->s.lerp.eFlags2;
	flags |= 0x200000;
}

// 0061E530  g_scr_main_mp.cpp:8239 (1402DE450)
void GScr_StopBurning(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	int &flags = ent->client ? ent->client->ps.eFlags2 : ent->s.lerp.eFlags2;
	flags &= ~0x200000;
}

// 0061E9F0  g_scr_main_mp.cpp:8466 (1402DEB20)
void GScr_DepthOfPlayerInWater(scr_entref_t entref)
{
	// B1007: the original assumes the entity has a client.
	Scr_AddInt(SCRIPTINSTANCE_SERVER, GetEntity(entref)->client->ps.waterlevel);
}

// 0061F5F0  g_scr_main_mp.cpp:8909 (1402DFD90)
void GScr_VisionSetLerpRatio(scr_entref_t entref)
{
	gclient_t *client = EffectClient(entref);
	float ratio = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	client->ps.visionSetLerpRatio = ratio >= 1.0f ? 1.0f : ratio > 0.0f ? ratio : 0.0f;
}

// 0061F8F0  g_scr_main_mp.cpp:9049 (1402E0120)
void GScr_StartPoisoning(scr_entref_t entref)
{
	EffectClient(entref)->ps.poisoned = 1;
}

// 0061F990  g_scr_main_mp.cpp:9070 (1402E0180)
void GScr_StopPoisoning(scr_entref_t entref)
{
	EffectClient(entref)->ps.poisoned = 0;
}

// 0061FA30  g_scr_main_mp.cpp:9091 (1402E01E0)
void GScr_StartBinocs(scr_entref_t entref)
{
	EffectClient(entref)->ps.binoculars = 1;
}

// 0061FAD0  g_scr_main_mp.cpp:9112 (1402E0240)
void GScr_StopBinocs(scr_entref_t entref)
{
	EffectClient(entref)->ps.binoculars = 0;
}

// 0061FB70  g_scr_main_mp.cpp:9132 (1402E02A0)
void GScr_IsFlared(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, !(EffectClient(entref)->ps.visionSetLerpRatio <= 0.0f));
}

// 0061FC00  g_scr_main_mp.cpp:9157 (1402E0350)
void GScr_IsPoisoned(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, EffectClient(entref)->ps.poisoned);
}

// 00622790  g_scr_main_mp.cpp:10510 (1402E3CC0)
void GScr_StopShellShock(scr_entref_t entref)
{
	playerState_s &ps = GetPlayerEntity(entref)->client->ps;
	ps.shellshockIndex = 0;
	ps.shellshockTime = 0;
	ps.shellshockDuration = 0;
	ps.pm_flags &= ~0x10000;
}

// 00622A60  g_scr_main_mp.cpp:10611 (1402E3FF0)
void GScr_GetEntnum(scr_entref_t entref)
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, entref.entnum);
}

// 00623750  g_scr_main_mp.cpp:11121 (1402E53D0)
void GScr_SetPlayerCurrentStreak(scr_entref_t entref)
{
	// B1007: the original assumes the entity has a client.
	gentity_t *ent = GetEntity(entref);
	ent->client->currentStreak = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
}

// 00626BC0  g_scr_main_mp.cpp:14265 (1402EAFF0)
void GScr_IsOnLadder(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (MovementFlags(entref) & 0x8) != 0);
}

// 00626C10  g_scr_main_mp.cpp:14289 (1402EB080)
void GScr_IsOnSlide(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (MovementFlags(entref) & 0x400000) != 0);
}

// 00626C60  g_scr_main_mp.cpp:14312 (1402EB200)
void GScr_IsMantling(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (MovementFlags(entref) & 0x4) != 0);
}

// 00626CE0  g_scr_main_mp.cpp:14365 (1402EB2E0)
void GScr_StartRagdoll(scr_entref_t entref)
{
	gentity_t *ent = GetEntity(entref);
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
		Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	ent->s.lerp.pos.trType = RagdollTrajectory(ent->s.lerp.pos.trType);
	ent->s.lerp.apos.trType = RagdollTrajectory(ent->s.lerp.apos.trType);
}

// 00626D50  g_scr_main_mp.cpp:14414 (1402EB350)
void GScr_IsRagdoll(scr_entref_t entref)
{
	unsigned char type = GetEntity(entref)->s.lerp.pos.trType;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, type >= TR_RAGDOLL && type <= TR_RAGDOLL_INTERPOLATE);
}

// 0062B5D0  g_scr_main_mp.cpp:18355 (1402F2150)
void GScr_SetMovingPlatformEnabled(scr_entref_t entref)
{
	GetEntity(entref)->s.lerp.eFlags2 |= 0x80000000u;
}

// 0062C950  g_scr_main_mp.cpp:19371 (1402F3A30)
void GScr_SetEntityAnimRate(scr_entref_t entref)
{
	// B1006: only Zombies stores the rate after checking it.
	GetEntity(entref);
	float rate = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
	if (!(rate >= 0.0f))
	{
		rate = 0.0f;
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "must be > 0");
	}
	else if (rate > 1.0f)
	{
		rate = 1.0f;
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "must be < 1");
	}
#ifdef T6_STORE_ZM
	if (entref.entnum < 62)
		g_per_ent_anim_rate[entref.entnum] = rate;
#endif
}

// 0062C9D0  g_scr_main_mp.cpp:19404 (1402F3A90)
void GScr_GetEntityAnimRate(scr_entref_t entref)
{
	// B1006: outside Zombies the rate is always normal speed.
	GetEntity(entref);
	float rate = 1.0f;
#ifdef T6_STORE_ZM
	if (entref.entnum < 62)
		rate = g_per_ent_anim_rate[entref.entnum];
#endif
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, rate);
}

// 0062CA00  g_scr_main_mp.cpp:19428 (1402F3AF0)
void GScr_IsZBarrier(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, GetEntity(entref)->s.eType == ET_ZBARRIER);
}
#endif
