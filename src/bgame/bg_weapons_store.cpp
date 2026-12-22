// bgame/bg_weapons.cpp (CoDMPServer_PC: bg_weapons.obj)
//
// What a player's weapon does during a step of their movement. So far the timer, Store builds.
#ifdef T6_STORE

#include "bgame/bg_pmove_store.h"
#include "universal/dvar.h"

#include <emmintrin.h>

extern const dvar_t *perk_weapReloadMultiplier;
extern const dvar_t *perk_weapRateMultiplier;
extern const dvar_t *perk_weapSwitchMultiplier;
extern const dvar_t *perk_weapTossMultiplier;
extern const dvar_t *perk_weapEquipmentUseMultiplier;
#ifndef T6_STORE_ZM
extern const dvar_t *perk_weapMeleeMultiplier;
#endif

Weapon BG_GetDualWieldWeapon(Weapon weapon);
void BG_GetPerks(Weapon weapon, unsigned int *perks);
bool BurstFirePending(playerState_s *ps);
bool PM_Weapon_BurstFireWaitingForTriggerRelease(pmove_t *pm, const WeaponDef *weapDef, Weapon weapon, int weaponstate);
void PM_Weapon_FinishRechamber(playerState_s *ps);
int PM_GetWeaponFireButton(Weapon weapon, pmove_t *pm, bool leftGun);

static bool HasPerk(const unsigned int *perks, int perk)
{
	return (perks[perk >> 5] >> (perk & 31)) & 1;
}

// Inlined.
static bool PM_Weapon_TriggerPullPending(const playerState_s *ps)
{
	return ps->weapFlags & (ps->bRunLeftGun ? PWF_TRIGGER_PENDING_LEFT : PWF_TRIGGER_PENDING);
}

// Back to the idle animation, unless it plays already; inlined.
static void PM_ContinueIdleAnim(playerState_s *ps)
{
	int &anim = ps->bRunLeftGun ? ps->weapAnimLeft : ps->weapAnim;
	if (!(anim & ~WEAPANIM_TOGGLE) || ps->pm_type >= 10)
		return;
	anim = ~anim & WEAPANIM_TOGGLE;
}

// The step's time as a perk speeds it up: to the nearest millisecond a step (B0198). As the Store inlines floorf, a
// time no int holds stays what the conversion makes of it.
static int ScaledMsec(int msec, float multiplier)
{
	float t = (float)msec / multiplier + 0.5f;
	const int whole = _mm_cvttss_si32(_mm_set_ss(t));
	if (whole != (int)0x80000000 && (float)whole != t)
		return whole - (int)(_mm_movemask_ps(_mm_set1_ps(t)) & 1);
	return whole;
}

// 0096A8A0  bg_weapons.cpp:3725
// Store: MP 14064A900, ZM 1406484A0
//
// Takes the step's time off the weapon's timers. Returns 1 when the delayed action (weaponDelay) is due in this step.
int PM_Weapon_WeaponTimeAdjust(pmove_t *pm, pml_t *pml)
{
	playerState_s *ps = pm->ps;
	const bool left = ps->bRunLeftGun;
	int &weaponstate = left ? ps->weaponstateLeft : ps->weaponstate;
	int &weaponTime = left ? ps->weaponTimeLeft : ps->weaponTime;
	int &weaponDelay = left ? ps->weaponDelayLeft : ps->weaponDelay;
	unsigned int &shotCount = left ? ps->weaponShotCountLeft : ps->weaponShotCount;
	const Weapon weapon = left ? BG_GetDualWieldWeapon(ps->weapon) : ps->weapon;
	const WeaponDef *weapDef = BG_GetWeaponDef(weapon);
	const WeaponDef *offHandWeapDef = BG_GetWeaponDef(ps->offHandWeapon);

	if (ps->weaponRestrictKickTime > 0)
	{
		ps->weaponRestrictKickTime -= pml->msec;
		if (ps->weaponRestrictKickTime < 0)
			ps->weaponRestrictKickTime = 0;
	}

	unsigned int perks[2] = {ps->perks[0], ps->perks[1]};
	BG_GetPerks(weapon, perks);
	int msec = pml->msec;
	const int state = weaponstate;
	const dvar_t *mayBeZero = nullptr;  // these two perks' multiplier may be 0: the wait ends in this step
	bool speedUp = false;
	const bool reloading = state >= WEAPONSTATE_RELOAD_FIRST && state <= WEAPONSTATE_RELOAD_LAST;
	const bool firing = (state >= WEAPONSTATE_FIRING && state <= WEAPONSTATE_RECHAMBERING) || state == WEAPONSTATE_CONTINUOUS_FIRE;
	if (reloading && HasPerk(perks, PERK_FAST_RELOAD))
		speedUp = true, mayBeZero = perk_weapReloadMultiplier;
	else if (firing && HasPerk(perks, PERK_RATE_OF_FIRE))
		speedUp = true, mayBeZero = perk_weapRateMultiplier;
	if (speedUp)
	{
		const float multiplier = Dvar_GetFloat(mayBeZero);
		if (multiplier == 0.0f)
			msec = weaponTime >= weaponDelay ? weaponTime : weaponDelay;
		else
			msec = ScaledMsec(msec, multiplier);
	}
	else if (HasPerk(perks, PERK_FAST_WEAPON_SWITCH) && state >= WEAPONSTATE_RAISING && state <= WEAPONSTATE_DROPPING_ALT &&
	         weapDef->offhandSlot != 4)
		msec = ScaledMsec(msec, Dvar_GetFloat(perk_weapSwitchMultiplier));
#ifndef T6_STORE_ZM  // compiled out of the Zombies build
	else if (state == WEAPONSTATE_MELEE_END)
	{
		if (HasPerk(perks, PERK_FAST_MELEE))
			msec = ScaledMsec(msec, Dvar_GetFloat(perk_weapMeleeMultiplier));
	}
#endif
	else if (state >= WEAPONSTATE_OFFHAND_FIRST && state <= WEAPONSTATE_OFFHAND_LAST && offHandWeapDef)
	{
		if (HasPerk(perks, PERK_FAST_TOSS) && offHandWeapDef->offhandSlot != 3)
			msec = ScaledMsec(msec, Dvar_GetFloat(perk_weapTossMultiplier));
		else if (HasPerk(perks, PERK_FAST_EQUIPMENT_USE) && offHandWeapDef->offhandSlot == 3)
			msec = ScaledMsec(msec, Dvar_GetFloat(perk_weapEquipmentUseMultiplier));
	}

	if (weaponTime != 0)
	{
		// what is left of the step when the delay runs out is dropped: B0189
		weaponTime -= msec;
		if (BG_GetFireType(ps->weapon) == WEAPON_FIRETYPE_STACKED && BurstFirePending(ps))
			weaponTime = 0;
		if (weaponTime <= 0)
		{
			if ((weaponstate == WEAPONSTATE_FIRING || weaponstate == WEAPONSTATE_CONTINUOUS_FIRE) && weapon.weaponIdx != 0)
			{
				const int fireType = BG_GetFireType(weapon);
				const bool burst = (fireType >= WEAPON_FIRETYPE_BURSTFIRE2 && fireType <= WEAPON_FIRETYPE_BURSTFIRE5) ||
				                   fireType == WEAPON_FIRETYPE_CHARGESHOT;
				if (burst && !BurstFirePending(ps))
				{
					weaponTime = weapDef->iBurstDelayTime != 0 ? weapDef->iBurstDelayTime : 1;
					PM_ContinueIdleAnim(ps);
					weaponstate = WEAPONSTATE_READY;
					return 0;
				}
			}
			if (PM_Weapon_BurstFireWaitingForTriggerRelease(pm, weapDef, weapon, weaponstate))
			{
				// the Store lets two of the switching states go on; the server holds every one
				weaponTime = weaponstate == WEAPONSTATE_RAISING_ALT || weaponstate == WEAPONSTATE_DROPPING_ALT ? 0 : 1;
				if (weaponstate >= WEAPONSTATE_RELOAD_FIRST && weaponstate <= WEAPONSTATE_RELOAD_LAST)
				{
					weaponTime = 0;
					shotCount = 0;
				}
				else if (weaponstate == WEAPONSTATE_RECHAMBERING)
				{
					PM_Weapon_FinishRechamber(ps);
				}
				else if (weaponstate == WEAPONSTATE_FIRING || weaponstate == WEAPONSTATE_FIRING_LAST ||
				         weaponstate == WEAPONSTATE_CONTINUOUS_FIRE ||
				         (weaponstate >= WEAPONSTATE_MELEE_INIT && weaponstate <= WEAPONSTATE_MELEE_END))
				{
					PM_ContinueIdleAnim(ps);
					weaponstate = WEAPONSTATE_READY;
				}
			}
			else
			{
				const int button = PM_GetWeaponFireButton(ps->weapon, pm, ps->bRunLeftGun);
				if ((!pm->cmd.button_bits.testBit(button) || PM_Weapon_TriggerPullPending(ps)) && !BurstFirePending(ps))
					shotCount = 0;
				weaponTime = 0;
			}
		}
	}

	if (ps->weaponstate >= WEAPONSTATE_DUAL_WIELD_FIRST && ps->weaponstate <= WEAPONSTATE_DUAL_WIELD_LAST)
	{
		const bool rightHeld = pm->cmd.button_bits.testBit(PM_GetWeaponFireButton(ps->weapon, pm, false));
		const bool leftHeld = pm->cmd.button_bits.testBit(PM_GetWeaponFireButton(ps->weapon, pm, true));
		if ((!rightHeld || PM_Weapon_TriggerPullPending(ps)) && !BurstFirePending(ps))
			ps->weaponShotCount = 0;
		ps->bRunLeftGun = !ps->bRunLeftGun;
		if ((!leftHeld || PM_Weapon_TriggerPullPending(ps)) && !BurstFirePending(ps))
			ps->weaponShotCountLeft = 0;
		ps->bRunLeftGun = !ps->bRunLeftGun;
	}

	if (weaponDelay != 0)
	{
		weaponDelay -= msec;
		if (weaponDelay <= 0)
		{
			weaponDelay = 0;
			return 1;
		}
	}
	return 0;
}
#endif
