// enhanced/cgame_mp/cg_view_mp.cpp: a shot kicks the view the same at any frame rate (P0097, B0199).
//
// The original moves the kick in steps of 5 ms and what is left of the frame, each by the speed at its end. The shorter
// the steps, the less the pull back to the centre is felt late and the lower the kick: a 1000 FPS game kicked less than a
// 60 FPS one. Here a step is always a millisecond, and frames are whole milliseconds long, so the kick is the same for any.
// Each step moves as a fifth of a 5 ms step does, so the kick is the one of the original's full steps, which every frame of
// 5 ms or longer is mostly made of.
#ifdef T6_STORE

#include "bgame/bg_pmove_store.h"
#include "cgame_mp/cg_local_mp.h"

Weapon BG_GetViewmodelWeaponIndex(const playerState_s *ps);
Weapon BG_GetDualWieldWeapon(Weapon weapon);
bool BG_IsDualWield(Weapon weapon);
float BG_GetChargeShotWeaponCenterSpeed(playerState_s *ps, Weapon weapon);
int PM_GetEffectiveStance(const playerState_s *ps);

static bool IsFiring(int weaponstate)
{
	return weaponstate == WEAPONSTATE_FIRING || weaponstate == WEAPONSTATE_CONTINUOUS_FIRE;
}

// How hard the view is pulled back from a kick; inlined.
static float KickCenterSpeed(playerState_s *ps, Weapon weapon)
{
	if (weapon.weaponIdx == 0)
		return 2400.0f;
	const WeaponVariantDef *variant = bg_weaponVariantDefs[weapon.weaponIdx];
	if (ps->fWeaponPosFrac > 0.5f)
	{
		float speed = BG_GetFireType(weapon) == WEAPON_FIRETYPE_CHARGESHOT ? BG_GetChargeShotWeaponCenterSpeed(ps, weapon)
		                                                                   : BG_GetADSViewKickCenterSpeed(weapon);
		const int stance = PM_GetEffectiveStance(ps);
		if (stance == 1)
			speed *= variant->weapDef->fAdsViewKickCenterProneScale;
		else if (stance == 2)
			speed *= variant->weapDef->fAdsViewKickCenterDuckedScale;
		return speed;
	}
	if (BG_IsDualWield(weapon))
	{
		const WeaponVariantDef *left = bg_weaponVariantDefs[BG_GetDualWieldWeapon(weapon).weaponIdx];
		if (IsFiring(ps->weaponstateLeft))
			return IsFiring(ps->weaponstate) ? left->fHipViewKickCenterSpeed + variant->fHipViewKickCenterSpeed
			                                 : left->fHipViewKickCenterSpeed;
		return variant->fHipViewKickCenterSpeed;
	}
	if (BG_GetFireType(weapon) == WEAPON_FIRETYPE_CHARGESHOT)
		return BG_GetChargeShotWeaponCenterSpeed(ps, weapon);
	return variant->fAdsViewKickCenterSpeed;  // from the hip too, for a single gun: B0200
}

#define KICK_STEP 0.001f  // seconds

// 004C24D0  cg_view_mp.cpp:1019
// Store: MP 14016B050, ZM 14016E1D0
void CG_KickAngles(cg_t *cg)
{
	playerState_s *ps = &cg->predictedPlayerState;
	const Weapon weapon = BG_GetViewmodelWeaponIndex(ps);
	for (int left = cg->frametime; left > 0; --left)
	{
		bool still = true;
		for (int i = 0; i < 3; ++i)
		{
			float &speed = cg->kickAVel.v[i];
			float &angle = cg->kickAngles.v[i];
			if (speed == 0.0f && angle == 0.0f)
				continue;
			still = false;
			const float pull = KickCenterSpeed(ps, weapon) * KICK_STEP;  // a step's change of speed
			float change;
			if (angle != 0.0f)
			{
				// Five steps move by speed - pull, .. speed - 5 pull: 15 pulls less than without one, where the original's
				// one step of 5 ms moves by speed - 5 pull for all of it, 25 less. Two more a step make up for it.
				const float back = angle > 0.0f ? -pull : pull;
				speed += back;
				change = (speed + 2.0f * back) * KICK_STEP;
			}
			else
			{
				// The original's first step from the centre is without a pull, all 5 ms of it. This one is only the first
				// of the five: it leaves with the speed and the way that the other four's pull takes back.
				const float out = speed > 0.0f ? pull : -pull;
				change = (speed + 2.0f * out) * KICK_STEP;
				speed += 4.0f * out;
			}
			if (angle * change < 0.0f)
				change *= 0.06f;  // back to the centre slowly
			const float moved = angle + change;
			if (moved * angle < 0.0f)
			{
				angle = 0.0f;
				speed = 0.0f;
				continue;
			}
			angle = moved;
			if (moved == 0.0f)
				speed = 0.0f;
			else if (moved > 10.0f || moved < -10.0f)
			{
				angle = moved > 0.0f ? 10.0f : -10.0f;
				speed = 0.0f;
			}
		}
		if (still)
			return;
	}
}
#endif
