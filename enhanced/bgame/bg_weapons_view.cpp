// enhanced/bgame/bg_weapons_view.cpp: the gun moves in the hands the same way at any frame rate (P0097, B0199).
//
// The original moves the gun (its lag behind the view, its kick, its shift with movement) by the frame's time: the kick in
// steps of 5 ms and what is left of the frame, the rest in one step. Steps of another length give another path. While
// movement is in fixed steps (P0095; enhanced/fixed_movement.h), the client's gun now moves in the same ones: at every
// multiple of 5 ms of the server's time, as the host moves it with each command, and in one more step up to the frame's
// time for the picture, made from a copy and thrown away. Nothing is shown late.
#ifdef T6_STORE

#include "bgame/bg_weapons_view_store.h"
#include "cgame_mp/cg_local_mp.h"
#include "enhanced/fixed_movement.h"
#include "universal/com_math.h"

Weapon BG_GetViewmodelWeaponIndex(const playerState_s *ps);

#define STEP_SECONDS (STEP_MSEC * 0.001f)

// The original's: springs the gun back from its kick, in steps of 5 ms and what is left.
static void BG_CalculateWeaponMovement_GunRecoil(weaponState_t *ws)
{
	const playerState_s *ps = ws->ps;
	const WeaponDef *weapDef = BG_GetWeaponDef(BG_GetViewmodelWeaponIndex(ps));
	if (!weapDef->aimDownSight)
		return;
	const float ads = ps->fWeaponPosFrac;
	const float accel = (weapDef->fAdsGunKickAccel - weapDef->fHipGunKickAccel) * ads + weapDef->fHipGunKickAccel;
	const float speedMax = (weapDef->fAdsGunKickSpeedMax - weapDef->fHipGunKickSpeedMax) * ads + weapDef->fHipGunKickSpeedMax;
	const float speedDecay = (weapDef->fAdsGunKickSpeedDecay - weapDef->fHipGunKickSpeedDecay) * ads + weapDef->fHipGunKickSpeedDecay;
	const float staticDecay = (weapDef->fAdsGunKickStaticDecay - weapDef->fHipGunKickStaticDecay) * ads + weapDef->fHipGunKickStaticDecay;
	for (float left = ws->frametime; left > 0.0f;)
	{
		float step = left;
		left = 0.0f;
		if (step > 0.005f)
		{
			left = step - 0.005f;
			step = 0.005f;
		}
		const bool pitchStill = BG_CalculateWeaponMovement_GunRecoil_SingleAngle(
			&ws->recoilAngles.x, &ws->recoilSpeed.x, step, weapDef->fGunMaxPitch, accel, speedMax, speedDecay, staticDecay);
		const bool yawStill = BG_CalculateWeaponMovement_GunRecoil_SingleAngle(
			&ws->recoilAngles.y, &ws->recoilSpeed.y, step, weapDef->fGunMaxYaw, accel, speedMax, speedDecay, staticDecay);
		if (pitchStill && yawStill)
			break;
	}
}

static void MoveGun(weaponState_t *ws)
{
	BG_CalculateWeaponMovement_Base(ws);
	BG_CalculateWeaponMovement_Sway(ws);
	BG_CalculateWeaponMovement_GunRecoil(ws);
	BG_CalculateWeaponMovement_Bob(ws);
}

static int FloorStep(int time)
{
	const int step = time / STEP_MSEC;
	return time < step * STEP_MSEC ? step - 1 : step;
}

// The client's own gun: ws comes with the state after the last whole step and leaves with the one after the newest, and
// the origin and angles are the frame's.
static void MoveGunInSteps(weaponState_t *ws, int msec, vec3_t *origin, vec3_t *angles)
{
	playerState_s *ps = &cgArray->predictedPlayerState;
	const int now = ws->time + ps->deltaTime;  // the server's time, which the commands count in
	// from the last step made here; a time long before or after that is another round or another life
	static int s_step;
	const int newest = FloorStep(now);
	const int from = newest - s_step >= -20 && newest - s_step <= 200 ? s_step : FloorStep(now - msec);
	const int steps = newest > from ? newest - from : 0;  // none while the server's clock is set back a little
	s_step = from + steps;
	const vec3_t view = ps->viewangles;
	const vec3_t viewFrom = ws->swayViewAngles;
	const float length = (float)(now - from * STEP_MSEC);  // since the state's step
	const float weaponFrametime = ws->frametime;
	ws->frametime = STEP_SECONDS;
	for (int i = 1; i <= steps; ++i)
	{
		// where the view was at the step's time, turning evenly since the last one
		const float part = (float)(i * STEP_MSEC) / length;
		for (int k = 0; k < 3; ++k)
			ps->viewangles.v[k] = part >= 1.0f ? view.v[k] : viewFrom.v[k] + AngleDelta(view.v[k], viewFrom.v[k]) * part;
		MoveGun(ws);
		vec3_t unused;
		BG_SetWeaponMovementAngles(ws, &unused);  // the breathing's strength moves in here
	}
	ps->viewangles = view;

	weaponState_t shown = *ws;
	const int rest = now - s_step * STEP_MSEC;
	shown.frametime = (float)(rest > 0 ? rest : 0) * 0.001f;
	MoveGun(&shown);
	if (angles)
		BG_SetWeaponMovementAngles(&shown, angles);
	if (origin)
		BG_SetWeaponMovementOrigin(&shown, origin);
	ws->damageKickAngles = shown.damageKickAngles;  // sent with the next command
	ws->bobAngles = shown.bobAngles;
	ws->frametime = weaponFrametime;
}

// 0097DBA0  bg_weapons_view.cpp:1159
// Store: MP 140660010, ZM 14065D700
void BG_CalculateWeaponMovement(weaponState_t *ws, vec3_t *origin, vec3_t *angles)
{
	// a second (CG_BuildWeaponState): the gun is to settle at once, after a spawn or a jump in time
	if (cgArray && ws->ps == &cgArray->predictedPlayerState && ws->frametime < 0.5f && CL_FixedMovement())
	{
		MoveGunInSteps(ws, cgArray->frametime, origin, angles);
		return;
	}
	MoveGun(ws);
	if (angles)
		BG_SetWeaponMovementAngles(ws, angles);
	if (origin)
		BG_SetWeaponMovementOrigin(ws, origin);
}
#endif
