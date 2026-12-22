// enhanced/bgame/bg_pmove.cpp: weapon delays that take exactly as long as they should (P0096;
// enhanced/exact_weapon_time.h). Pmove as in src/bgame/bg_pmove_store.cpp, with two changes: after each step, what the step
// had left when a weapon's delay ran out is taken off the delay that started, and the server says that it does so.
#ifdef T6_STORE

#include "bgame/bg_pmove_store.h"
#include "enhanced/exact_weapon_time.h"
#include "qcommon/qcommon.h"
#include "universal/com_math.h"
#include "universal/dvar.h"

extern const dvar_t *bg_movingPlatformPitchScale;

void BG_AdjustPositionForMover(unsigned char handler, LocalClientNum_t localClientNum, int moverEntityNum, int fromTime,
                               int toTime, vec3_t *position, vec3_t *angles);
void AdjustMovers(unsigned char handler, LocalClientNum_t localClientNum, int time, bool actorPhys);
void RestoreMovers(unsigned char handler, LocalClientNum_t localClientNum, bool actorPhys);
void BG_TakeWeaponTimeLeftOver(pmove_t *pm);  // enhanced/bgame/bg_weapons.cpp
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
		BG_TakeWeaponTimeLeftOver(pm);
		pm->oldcmd = pm->cmd;
	}
}

// 0094E0F0  bg_pmove.cpp:7600
// Store: MP 1406304F0, ZM 14062FEC0
void Pmove(pmove_t *pm)
{
	playerState_s *ps = pm->ps;
	if (pm->handler == PMOVE_HANDLER_SERVER)
		ps->otherFlags |= POF_EXACT_WEAPON_TIME;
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
#endif
