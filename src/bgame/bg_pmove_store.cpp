// bgame/bg_pmove.cpp (CoDMPServer_PC: bg_pmove.obj)
//
// The player's movement, Store builds. Pmove is one command run for one player, by the server for each command that
// arrives and by the client's prediction for each the server has not answered yet.
#ifdef T6_STORE

#include "bgame/bg_pmove_store.h"
#include "bgame/bg_weapons_store.h"
#include "live/live_stats_store.h"
#include "qcommon/qcommon.h"
#include "universal/com_math.h"
#include "universal/dvar.h"

extern const dvar_t *bg_movingPlatformPitchScale;
extern const dvar_t *player_bayonetLaunchProof;
extern const dvar_t *player_bayonetLaunchZCap;
extern const dvar_t *player_standingViewHeight;
extern const dvar_t *player_strafeSpeedScale;
extern const dvar_t *player_backSpeedScale;
extern const dvar_t *tu7_clampMeleeChargeJumping;
extern const dvar_t *tu7_clampMeleeChargeJumpingMaxZVel;
extern const dvar_t *tu7_clampMeleeChargeHorzLaunch;

float Vec3Normalize(vec3_t &v);
float PM_GetMoveSpeedScale(pmove_t *pm, const WeaponDef *weapDef);
float PM_CmdScaleForStance(const pmove_t *pm);

void BG_AdjustPositionForMover(unsigned char handler, LocalClientNum_t localClientNum, int moverEntityNum, int fromTime,
                               int toTime, vec3_t *position, vec3_t *angles);
void AdjustMovers(unsigned char handler, LocalClientNum_t localClientNum, int time, bool actorPhys);
void RestoreMovers(unsigned char handler, LocalClientNum_t localClientNum, bool actorPhys);
void gjkcc_prolog(gjkcc_input_t *input, const vec3_t *position);
void gjkcc_epilog(gjkcc_input_t *input, const vec3_t *position);

enum
{
	ENTITYNUM_WORLD = 0x3FE,
	ENTITYNUM_NONE = 0x3FF,
	MAX_CLIENTS = 0x12,
	DISSOCIATE_MOVER_DELAY = 2000,  // milliseconds a player in the air still moves with what they stood on
	MAX_COMMAND_MSEC = 150,
	MAX_STEP_MSEC = 66,
	PLAYER_PROXIMITY_MASK = 0x3818813,
};

// Pmove_1, inlined.
static void Pmove_1(pmove_t *pm)
{
	playerState_s *ps = pm->ps;
	const int finalTime = pm->cmd.serverTime;
	if (finalTime < ps->commandTime)
		return;
	if (finalTime > ps->commandTime + MAX_COMMAND_MSEC)
		ps->commandTime = finalTime - MAX_COMMAND_MSEC;
	pm->numtouch = 0;
	pm->numGlassTouch = 0;
	while (ps->commandTime != finalTime)
	{
		int msec = finalTime - ps->commandTime;
		if (msec > MAX_STEP_MSEC)
			msec = MAX_STEP_MSEC;
		pm->cmd.serverTime = ps->commandTime + msec;
		PmoveSingle(pm);
		pm->oldcmd = pm->cmd;
	}
}

// 0094E0F0  bg_pmove.cpp:7600
// Store: MP 1406304F0, ZM 14062FEC0
void Pmove(pmove_t *pm)
{
	playerState_s *ps = pm->ps;
	// what the player moves with: the thing they stand on, and for two seconds after leaving it
	const int ground = ps->groundEntityNum;
	if (!(ps->pm_flags & 0xC))
	{
		bool dissociate = ground == ENTITYNUM_WORLD;
		if (!dissociate)
		{
			if (ground != ENTITYNUM_NONE && ground >= MAX_CLIENTS &&
			    (ps->moverEntityNum != ground || pm->cmd.serverTime > ps->moverTimestamp))
			{
				ps->moverEntityNum = ground;
				ps->moverTimestamp = pm->cmd.serverTime;
			}
			dissociate = pm->cmd.serverTime > ps->moverTimestamp + DISSOCIATE_MOVER_DELAY || ps->pm_type == 1 ||
			             ps->pm_type == 0xB;
		}
		if (dissociate)
			ps->moverEntityNum = ENTITYNUM_NONE;
		// the server's test for pm_type 2 and 3 is not in the Store builds
	}

	vec3_t angles = ps->viewangles;
	BG_AdjustPositionForMover(pm->handler, (LocalClientNum_t)pm->localClientNum, ps->moverEntityNum, ps->commandTime,
	                          pm->cmd.serverTime, &ps->origin, &angles);
	ps->delta_angles.y += AngleDelta(angles.y, ps->viewangles.y);
	ps->delta_angles.x += AngleDelta(angles.x, ps->viewangles.x) * Dvar_GetFloat(bg_movingPlatformPitchScale);

	AdjustMovers(pm->handler, (LocalClientNum_t)pm->localClientNum, pm->cmd.serverTime, false);
	// setup_gjkcc_input, inlined
	gjkcc_input_t input;
	input.gjkcc_id = (unsigned int)(unsigned long long)pm;
	input.is_server_thread = pm->handler == PMOVE_HANDLER_SERVER;
	input.proximity_data = (playerProximity_t *)pm->proximity_data;
	input.proximity_mask = PLAYER_PROXIMITY_MASK;
	input.m_ent_num = pm->handler == PMOVE_HANDLER_SERVER ? ps->clientNum : -1;
	input.m_gjk_query_flags = 3;
	input.m_gjk_cg = nullptr;
	input.m_mat = nullptr;
	input.create_info = nullptr;
	pm->m_gjkcc_input = &input;
	gjkcc_prolog(&input, &ps->origin);
	Pmove_1(pm);
	gjkcc_epilog(&input, &pm->ps->origin);
	pm->m_gjkcc_input = nullptr;
	RestoreMovers(pm->handler, (LocalClientNum_t)pm->localClientNum, false);
}

// 009419D0  bg_pmove.cpp:578 (140624410): 0 standing, 1 lying down, 2 crouching. At
// the view height 0x16 the water decides: lying on dry ground, crouching in shallow water, standing in deep
int PM_GetEffectiveStance(const playerState_s *ps)
{
	if (ps->viewHeightTarget == 0x16)
	{
		if (ps->waterlevel < 3)
			return (ps->waterlevel != 0) + 1;
		return 0;
	}
	if (ps->viewHeightTarget == 0x28)
		return 2;
	return ps->viewHeightTarget == 0xB;
}

// 009445C0  bg_pmove.cpp:4687 (14062A2D0): the step's place in the walk cycle, 0 to 255
int BG_CalcBob(pmove_t *pm, pml_t *pml, int bobCycle, float bobmove)
{
	const playerState_s *ps = pm->ps;
	float bob = (float)pml->msec * bobmove;
	if (ps->pm_flags & PMF_DTP)
		bob *= BG_GetWeaponDef(ps->weapon)->fDtpCycleScale;
	else if ((ps->pm_flags & PMF_SPRINTING) && ps->viewHeightTarget == 0x28)
		bob *= BG_GetWeaponDef(ps->weapon)->fDuckedSprintCycleScale;
	else if (((ps->pm_flags & PMF_SPRINTING) && !(ps->weapFlags & 0x1000000)) || ps->waterlevel >= 4)
		bob *= BG_GetWeaponDef(ps->weapon)->fSprintCycleScale;
	return (int)(bob + (float)bobCycle) & 0xFF;
}

// 00945CC0  bg_pmove.cpp:6287 (14062DFE0)
void PM_MeleeChargeClear(playerState_s *ps)
{
	ps->pm_flags &= ~PMF_MELEE_CHARGE;
	ps->meleeChargeDist = 0;
	ps->meleeChargeTime = 0;
	ps->meleeChargeEnt = ENTITYNUM_NONE;
	if (Dvar_GetBool(player_bayonetLaunchProof))
		ps->velocity.z = I_fmin(ps->velocity.z, Dvar_GetFloat(player_bayonetLaunchZCap));
}

// 00946020  bg_pmove.cpp:6423 (14062E150): whether a charge at a melee victim goes on. One that leaves the ground too
// fast ends, slowed to the player's speed.
bool PM_IsValidCharge(pmove_t *pm)
{
	playerState_s *ps = pm->ps;
	const bool valid = (ps->pm_flags & PMF_MELEE_CHARGE) && ps->pm_type == PM_NORMAL && !(ps->eFlags & 0x300) &&
	                   !(ps->pm_flags & 0xC);
	if (Dvar_GetBool(tu7_clampMeleeChargeJumping) && valid && ps->groundEntityNum == ENTITYNUM_NONE &&
	    Dvar_GetFloat(tu7_clampMeleeChargeJumpingMaxZVel) < ps->velocity.z)
	{
		if (Dvar_GetBool(tu7_clampMeleeChargeHorzLaunch) &&
		    ps->velocity.x * ps->velocity.x + ps->velocity.y * ps->velocity.y + ps->velocity.z * ps->velocity.z >
		        (float)ps->speed * (float)ps->speed)
		{
			Vec3Normalize(ps->velocity);
			const float speed = (float)ps->speed;
			ps->velocity.x *= speed;
			ps->velocity.y *= speed;
			ps->velocity.z *= speed;
		}
		return false;
	}
	return valid;
}

// 009481A0  bg_pmove.cpp:4441 (14062A100): the player's speed for the way the command moves, slower to the side and
// back, and for the weapon held
float PM_GetMaxSpeed(pmove_t *pm, int walking, int sprinting)
{
	const float strafeScale = Dvar_GetFloat(player_strafeSpeedScale);
	const float backScale = Dvar_GetFloat(player_backSpeedScale);
	const playerState_s *ps = pm->ps;
	float speed = (float)ps->speed;
	if (pm->cmd.forwardmove)
	{
		if (pm->cmd.rightmove)
		{
			speed *= (strafeScale - 1.0f) * 0.375f + 1.0f;
			if (pm->cmd.forwardmove < 0)
				speed *= backScale * 0.5f + 0.5f;
		}
		else if (pm->cmd.forwardmove < 0)
			speed *= backScale;
	}
	else if (pm->cmd.rightmove)
		speed *= (strafeScale - 1.0f) * 0.75f + 1.0f;

	if (walking)
		speed *= 0.4f;
	else if (sprinting)
		speed *= 1.5f;  // BG_GetSprintSpeedScale, inlined: the server's asks the weapon

	if (ps->weapon.weaponData && ps->weapon.weaponIdx)
	{
		if (BG_GetWeaponDef(ps->weapon)->moveSpeedScale > 0.0f && !(ps->pm_flags & PMF_ADS))
			speed *= PM_GetMoveSpeedScale(pm, BG_GetWeaponDef(ps->weapon));
		else
			speed *= BG_GetADSMoveSpeedScale(ps->weapon);
	}
	return speed * PM_CmdScaleForStance(pm) * pm->ps->moveSpeedScaleMultiplier;
}

// 00941610  bg_pmove.cpp:328 (1406240F0): in Zombies a perk keeps heavy weapons from slowing a sprint
float PM_GetMoveSpeedScale(pmove_t *pm, const WeaponDef *weapDef)
{
	enum { PERK_UNLIMITED_SPRINT_SPEED = 0x25 };  // name made up
	if (Com_SessionMode_IsMode(SESSIONMODE_ZOMBIES) && (pm->ps->pm_flags & PMF_SPRINTING))
	{
		const playerState_s *ps = pm->ps;
		if ((ps->perks[PERK_UNLIMITED_SPRINT_SPEED >> 5] & (1u << (PERK_UNLIMITED_SPRINT_SPEED & 31))) ||
		    BG_WeaponHasPerk(BG_GetViewmodelWeaponIndex(ps), PERK_UNLIMITED_SPRINT_SPEED))
		{
			if (weapDef->moveSpeedScale < 1.1f)
				return 1.1f;
		}
	}
	return weapDef->moveSpeedScale;
}

// name made up (140627EB0; inlined in the server's PM_CmdScaleForStance): how far the view has come from one height to
// another, 0 when it isn't on that way
float PM_GetViewHeightLerp(const pmove_t *pm, int fromHeight, int toHeight)
{
	const playerState_s *ps = pm->ps;
	if (!ps->viewHeightLerpTime || toHeight != ps->viewHeightLerpTarget)
		return 0.0f;
	if (toHeight == 0x28 && !(fromHeight == 0xB && !ps->viewHeightLerpDown) &&
	    !(fromHeight == Store_DvarGetInt(player_standingViewHeight) && ps->viewHeightLerpDown))
		return 0.0f;
	const float perMillisecond = ps->viewHeightLerpTarget == 0xB                                ? 1.0f / 600.0f
	                             : ps->viewHeightLerpTarget == 0x28 && !ps->viewHeightLerpDown ? 1.0f / 400.0f
	                                                                                             : 1.0f / 200.0f;
	const float fraction = (float)(pm->cmd.serverTime - ps->viewHeightLerpTime) * perMillisecond;
	if (fraction < 0.0f)
		return 0.0f;
	return fraction < 1.0f ? fraction : 1.0f;
}

// 009470F0  bg_pmove.cpp:797 (1406246E0): 0.15 lying down, 0.65 crouching, and between them on the way
float PM_CmdScaleForStance(const pmove_t *pm)
{
	const playerState_s *ps = pm->ps;
	if (ps->pm_flags & 0x200000)
		return 1.0f;
	if (ps->viewHeightLerpTime && ps->viewHeightLerpTarget == 0xB)
	{
		float fraction = (float)(pm->cmd.serverTime - ps->viewHeightLerpTime) * (1.0f / 600.0f);
		if (fraction >= 0.0f)
		{
			if (fraction > 1.0f)
				fraction = 1.0f;
			if (fraction != 0.0f)
				return (1.0f - fraction) * 0.65f + fraction * 0.15f;
		}
	}
	const float fraction = PM_GetViewHeightLerp(pm, 0xB, 0x28);
	if (fraction != 0.0f)
		return (1.0f - fraction) * 0.15f + fraction * 0.65f;
	switch (ps->viewHeightTarget == 0x16 ? ps->waterlevel >= 3 ? 0 : (ps->waterlevel != 0) + 1
	        : ps->viewHeightTarget == 0x28 ? 2
	                                       : ps->viewHeightTarget == 0xB)  // PM_GetEffectiveStance, inlined
	{
	case 1:
		return 0.15f;
	case 2:
		return 0.65f;
	default:
		return 1.0f;
	}
}
#endif
