// cgame_mp/cg_view_mp.cpp (CoDMPServer_PC: cg_view_mp.obj)
//
// The player's view. So far CG_KickAngles, Store builds; the camera's other parts are in cg_*_store.cpp.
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

// 004C24D0  cg_view_mp.cpp:1019
// Store: MP 14016B050, ZM 14016E1D0
//
// Moves the view's kick on by the frame's time and pulls it back to the centre, in steps of 5 ms and what is left: a
// step moves by the speed at its end, so shorter steps kick higher (B0199).
void CG_KickAngles(cg_t *cg)
{
	playerState_s *ps = &cg->predictedPlayerState;
	const Weapon weapon = BG_GetViewmodelWeaponIndex(ps);
	for (int left = cg->frametime; left > 0; left -= 5)
	{
		const float step = (float)(left > 5 ? 5 : left) * 0.001f;
		for (int i = 0; i < 3; ++i)
		{
			float &speed = cg->kickAVel.v[i];
			float &angle = cg->kickAngles.v[i];
			if (speed == 0.0f && angle == 0.0f)
				continue;
			if (angle != 0.0f)
				speed += (angle > 0.0f ? -1.0f : 1.0f) * KickCenterSpeed(ps, weapon) * step;
			float change = speed * step;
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
	}
}
#endif
