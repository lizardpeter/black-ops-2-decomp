// Compare firing decisions and the complete player state, including the case where the hand being
// queried differs from the one whose animation is running.
#include "bgame/bg_weapons_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
WeaponVariantDef *bg_weaponVariantDefs[256];
const dvar_t *bg_chargeShotFireWhenQueueReachesMax, *bg_chargeShotMaxBulletsInQueue;
const dvar_t *bg_chargeShotAutoFireDelay, *bg_chargeShotQueueTime;
const dvar_t *tu12_zm_stop_firing_when_overheated, *mantle_enable, *tu5_uav_ads_fix, *tu12_zm_stack_fire_fix;

extern "C" int CheckFiring(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	const dvar_t **globals[] = {&bg_chargeShotFireWhenQueueReachesMax, &bg_chargeShotMaxBulletsInQueue,
	                           &bg_chargeShotAutoFireDelay, &bg_chargeShotQueueTime,
	                           &tu12_zm_stop_firing_when_overheated, &mantle_enable, &tu5_uav_ads_fix,
	                           &tu12_zm_stack_fire_fix};
	dvar_t settings[8] = {};
	for (int i = 0; i < 8; ++i)
	{
		if (i >= 1 && i <= 3)
		{
			settings[i].type = DVAR_TYPE_INT;
			settings[i].current.integer = next() % (i == 1 ? 10 : 150);
		}
		else
		{
			settings[i].type = DVAR_TYPE_BOOL;
			settings[i].current.enabled = next() & 1;
		}
		*globals[i] = next() % 9 ? &settings[i] : nullptr;
		*reinterpret_cast<const dvar_t **>(image + rva[7 + i]) = *globals[i];
	}

	playerState_s ps = {};
	pmove_t pm = {};
	pm.ps = &ps;
	WeaponDef defs[3] = {};
	WeaponVariantDef variants[3] = {};
	WeaponAttachmentUnique base = {};
	WeaponAttachmentUnique *uniques[] = {&base};
	for (int i = 0; i < 3; ++i)
	{
		bg_weaponVariantDefs[i] = &variants[i];
		reinterpret_cast<WeaponVariantDef **>(image + rva[6])[i] = &variants[i];
		variants[i].weapDef = &defs[i];
		variants[i].attachmentUniques = uniques;
		variants[i].iClipSize = 8;
		WeaponDef &def = defs[i];
		def.weapType = (weapType_t)(next() % 9);
		def.hasDetonator = next() & 1;
		def.fireType = (weapFireType_t)(next() % 10);
		def.overheatWeapon = next() & 1;
		def.overheatEndVal = float(next() % 112);
		def.iShotsBeforeRechamber = next() % 3;
		def.bBoltAction = next() & 1;
		def.bDualWield = next() & 1;
		def.dualWieldWeaponIndex = i == 1 ? 2 : 1;
		def.freezeMovementWhenFiring = next() % 3 == 0;
		def.bCanUseInVehicle = next() % 5 == 0;
		def.stackFire = next() % 7;
	}

	ps.weapon.weaponIdx = seed % 23 ? 1 : 0;
	ps.eFlags2 = next() % 13 ? 0 : 0x10000000;
	ps.vehicleState.entity = next() % 11 ? 1023 : 44;
	ps.groundEntityNum = next() % 2 ? 1023 : 71;
	ps.weaponShotCount = next() % 7;
	ps.weaponShotCountLeft = next() % 7;
	ps.bRunLeftGun = next() & 1;
	ps.weaponSpinLerp = seed % 37 ? float(next() % 6) * 0.25f : __builtin_nanf("");
	ps.weapFlags = next() & 1 ? PWF_CHARGING_SHOT : 0;
	ps.chargeShotTimer = next() % 1200;
	ps.chargeShotLevel = next() % 12;
	ps.pm_type = next() % 12;
	ps.pm_flags = next();
	ps.mantleFlags = next();
	ps.weapAnim = next() & 1 ? next() : (next() & WEAPANIM_TOGGLE);
	ps.weapAnimLeft = next() & 1 ? next() : (next() & WEAPANIM_TOGGLE);
	ps.weaponstate = next() & 1 ? WEAPONSTATE_FIRING : WEAPONSTATE_RECHAMBERING;
	ps.weaponstateLeft = next() & 1 ? WEAPONSTATE_FIRING : WEAPONSTATE_RECHAMBERING;
	for (int i = 1; i < 3; ++i)
	{
		int slot = i == 1 ? next() % 7 : 7 + next() % 8;
		auto &held = ps.heldWeapons[slot];
		held.weapon.weaponIdx = i;
		held.needsRechamber = next() & 1;
		held.overHeating = next() & 1;
		held.heatPercent = seed % 41 ? float(next() % 113) : __builtin_nanf("");
		ps.ammoInClip[slot].count = next() % 3;
		ps.ammoNotInClip[slot].count = next() % 3;
	}
	pm.cmd.button_bits.array[0] = next() << 8 | next();
	pm.oldcmd.button_bits.array[0] = next() << 8 | next();
	pm.cmd.lastInput = next() & 1;
	const bool left = next() & 1;
	const bool check = next() & 1;
	const int delayed = next() % 4 == 0;
	Weapon query = {};
	query.weaponIdx = next() % 2 + 1;
	using Mantle = bool (MS *)(const playerState_s *);
	using Charge = bool (MS *)(playerState_s *, pmove_t *);
	using Hot = bool (MS *)(const playerState_s *, Weapon);
	using Heat = float (MS *)(const playerState_s *, Weapon);
	using Update = void (MS *)(playerState_s *, Weapon, float);
	using Should = int (MS *)(pmove_t *, int, bool, bool);
	if (reinterpret_cast<Mantle>(image + rva[0])(&ps) != Mantle_IsWeaponEquipped(&ps))
		return 1;
	if (reinterpret_cast<Charge>(image + rva[1])(&ps, &pm) != ShouldFireChargeShotWeapon(&ps, &pm))
		return 2;
	if (reinterpret_cast<Hot>(image + rva[2])(&ps, query) != BG_PlayerWeaponOverheating(&ps, query))
		return 3;
	float x = reinterpret_cast<Heat>(image + rva[3])(&ps, query);
	float y = BG_PlayerWeaponOverheatPercent(&ps, query);
	if (memcmp(&x, &y, sizeof(x)))
		return 4;

	playerState_s copy = ps;
	float change = float(int(next() % 161) - 80);
	reinterpret_cast<Update>(image + rva[4])(&ps, query, change);
	BG_PlayerWeaponOverheatUpdate(&copy, query, change);
	if (memcmp(&ps, &copy, sizeof(ps)))
		return 5;
	int result = reinterpret_cast<Should>(image + rva[5])(&pm, delayed, check, left);
	pm.ps = &copy;
	if (result != PM_Weapon_ShouldBeFiring(&pm, delayed, check, left) || memcmp(&ps, &copy, sizeof(ps)))
		return 6;
	return 0;
}
