// game/g_items.cpp, Store build: weapons and what lies about to be picked up. Each comment gives the server's address and
// the Store MP's.
#define T6_SOURCE "game/g_items.cpp"
#ifdef T6_STORE
#include "game/g_script_args_store.h"

extern unsigned int bg_lastParsedWeaponIndex;

enum
{
	CS_WEAPONFILE = 0x92A,  // descriptive
	MAX_WEAPONFILE_CONFIGSTRINGS = 256,
};

// 005E4920  game/g_items.cpp:1480 (1402962D0): tells the clients every weapon that was loaded: its number, its name and,
// for one with variants, how many
void SaveRegisteredWeapons()
{
	level.registerWeapons = 0;
	int count = 0;
	Weapon weapon;
	weapon.weaponData = 1;
	for (; weapon.weaponIdx < bg_lastParsedWeaponIndex + 1; ++weapon.weaponIdx)
	{
		const WeaponVariantDef *variant = bg_weaponVariantDefs[weapon.weaponIdx];
		if (variant->iVariantCount < 0)
			continue;
		if (count >= MAX_WEAPONFILE_CONFIGSTRINGS)
		{
			Com_Error(ERR_DROP, "SaveRegisteredWeapons: Too many weapon configstrings.  Max is %i.\n", MAX_WEAPONFILE_CONFIGSTRINGS);
			return;
		}
		if (variant->iVariantCount)
			SV_SetConfigstring(CS_WEAPONFILE + count, va("%i %s %i", weapon.weaponIdx, variant->szInternalName, variant->iVariantCount));
		else
			SV_SetConfigstring(CS_WEAPONFILE + count, va("%i %s", weapon.weaponIdx, variant->szInternalName));
		++count;
	}
}
#endif
