// Store weapon queries that check the supplied name before inspecting the weapon.
#pragma once
#include "game/g_script_args_store.h"
#include "bgame/bg_weapons_store.h"

void Scr_VerifyWeaponIndex(Weapon weapon, const char *weaponName);

// name made up: argument zero and the inlined call to Scr_VerifyWeaponIndex.
static inline Weapon VerifiedWeapon()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = G_GetWeaponForName(name);
	Scr_VerifyWeaponIndex(weapon, name);
	return weapon;
}
