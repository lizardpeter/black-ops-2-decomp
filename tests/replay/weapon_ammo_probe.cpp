// Shared ammunition, aliases, attachments, empty slots and duplicate entries.
#include "bgame/bg_weapons_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
WeaponDef *bg_sharedAmmoCaps[256];
static WeaponDef defs[20];
static WeaponVariantDef variants[20];
static Weapon clips[20], pools[20], alts[20];

const WeaponDef *BG_GetWeaponDef(Weapon weapon) { return &defs[weapon.weaponIdx]; }
const Weapon BG_GetWeaponForAmmoClip(Weapon weapon) { return clips[weapon.weaponIdx]; }
const Weapon BG_GetWeaponForAmmoPool(Weapon weapon) { return pools[weapon.weaponIdx]; }
Weapon BG_GetAltWeapon(Weapon weapon) { return alts[weapon.weaponIdx]; }
int BG_GetClipSize(Weapon weapon) { return variants[weapon.weaponIdx].iClipSize; }

extern "C" Weapon MS ClipHook(Weapon weapon) { return BG_GetWeaponForAmmoClip(weapon); }
extern "C" Weapon MS PoolHook(Weapon weapon) { return BG_GetWeaponForAmmoPool(weapon); }
extern "C" Weapon MS AltHook(Weapon weapon) { return BG_GetAltWeapon(weapon); }
extern "C" int MS SizeHook(Weapon weapon) { return BG_GetClipSize(weapon); }

extern "C" int CheckAmmo(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	Weapon weapons[20] = {};
	playerState_s ps = {};
	for (int i = 1; i < 20; ++i)
		weapons[i].weaponData = i | ((next() % 5) << 8);

	for (int i = 0; i < 20; ++i)
	{
		variants[i].weapDef = &defs[i];
		variants[i].iClipSize = next() % 52 + 1;
		reinterpret_cast<WeaponVariantDef **>(image + rva[5])[i] = &variants[i];
		defs[i].iSharedAmmoCapIndex = i && next() % 2 ? int(next() % 3) : -1;
		defs[i].iSharedAmmoCap = next() % 2048;
		defs[i].bClipOnly = next() % 2;
		defs[i].inventoryType = next() % 2 ? WEAPINVENTORY_ALTMODE : WEAPINVENTORY_PRIMARY;
		defs[i].iMaxAmmo = i ? next() % 250 : 0;
		defs[i].ammoCountClipRelative = next() % 2;
		pools[i] = weapons[next() % 2 ? i : next() % 20];
		clips[i] = weapons[next() % 2 ? i : next() % 20];
		alts[i] = weapons[next() % 20];
	}
	for (int i = 0; i < 3; ++i)
	{
		bg_sharedAmmoCaps[i] = &defs[17 + i];
		reinterpret_cast<WeaponDef **>(image + rva[6])[i] = bg_sharedAmmoCaps[i];
	}
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
	{
		ps.heldWeapons[i].weapon = weapons[next() % 4 ? i + 1 : next() % 20];
		ps.ammoNotInClip[i].count = next() % 512;
		ps.ammoInClip[i].count = int(next() % 60) - 5;
	}
	Weapon target = weapons[seed % 19 + 1];
	Weapon skip = seed % 3 ? weapons[next() % 20] : weapons[0];
	using Max = int (MS *)(const playerState_s *, Weapon, Weapon);
	using Get = int (MS *)(const playerState_s *, Weapon);
	using Use = int (MS *)(playerState_s *, Weapon, int);
	if (reinterpret_cast<Max>(image + rva[0])(&ps, target, skip) != BG_GetAmmoPlayerMax(&ps, target, skip))
		return 1;
	if (reinterpret_cast<Get>(image + rva[1])(&ps, target) != BG_GetMaxPickupableAmmo(&ps, target))
		return 2;
	if (reinterpret_cast<Get>(image + rva[2])(&ps, target) != BG_GetTotalAmmoReserve(&ps, target))
		return 3;
	if (reinterpret_cast<Get>(image + rva[3])(&ps, target) != BG_WeaponAmmo(&ps, target))
		return 4;
	clips[target.weaponIdx] = ps.heldWeapons[next() % NUM_HELD_WEAPONS].weapon;
	playerState_s copy = ps;
	int amount = int(next() % 100) - 10;
	int result = reinterpret_cast<Use>(image + rva[4])(&ps, target, amount);
	if (result != PM_WeaponUseAmmo(&copy, target, amount) || memcmp(&ps, &copy, sizeof(ps)))
		return 5;
	return 0;
}
