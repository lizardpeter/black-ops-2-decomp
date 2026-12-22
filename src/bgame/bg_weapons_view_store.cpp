// bgame/bg_weapons_view.cpp (CoDMPServer_PC: bg_weapons_view.obj)
//
// How the gun moves in the hands, for the client's picture and for the server's shots. So far
// BG_CalculateWeaponMovement, Store builds.
#ifdef T6_STORE

#include "bgame/bg_weapons_view_store.h"

Weapon BG_GetViewmodelWeaponIndex(const playerState_s *ps);

// 0097BF50's file, bg_weapons_view.cpp: inlined. Springs the gun back from its kick, in steps of 5 ms and what is left
// of the frame, so the path depends a little on the frame rate (B0199).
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

// 0097DBA0  bg_weapons_view.cpp:1159
// Store: MP 140660010, ZM 14065D700
void BG_CalculateWeaponMovement(weaponState_t *ws, vec3_t *origin, vec3_t *angles)
{
	BG_CalculateWeaponMovement_Base(ws);
	BG_CalculateWeaponMovement_Sway(ws);
	BG_CalculateWeaponMovement_GunRecoil(ws);
	BG_CalculateWeaponMovement_Bob(ws);
	if (angles)
		BG_SetWeaponMovementAngles(ws, angles);
	if (origin)
		BG_SetWeaponMovementOrigin(ws, origin);
}
#endif
