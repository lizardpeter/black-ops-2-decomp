// game/g_weapon.cpp: the weapon and the vectors used for a shot.
#pragma once
#include "bgame/bg_public.h"

struct weaponParms
{
	vec3_t forward;
	vec3_t right;
	vec3_t up;
	vec3_t muzzleTrace;
	vec3_t gunForward;
	Weapon weapon;
	const WeaponVariantDef *weapVariantDef;
	const WeaponDef *weapDef;
};
static_assert(__builtin_offsetof(weaponParms, muzzleTrace) == 0x24, "weaponParms.muzzleTrace");
static_assert(__builtin_offsetof(weaponParms, weapon) == 0x3C, "weaponParms.weapon");
static_assert(__builtin_offsetof(weaponParms, weapVariantDef) == 0x40, "weaponParms.weapVariantDef");
static_assert(__builtin_offsetof(weaponParms, weapDef) == 0x48, "weaponParms.weapDef");
