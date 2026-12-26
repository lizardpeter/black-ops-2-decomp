// game/g_weapon.cpp, Store build: the weapons the server loads. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "game/g_weapon.cpp"
#ifdef T6_STORE
#include "game/g_script_args_store.h"

#include <string.h>

extern unsigned int bg_lastParsedWeaponIndex;
extern int itemRegistered[256];
extern int g_weaponInfoMemory;  // name made up: what Com_SetWeaponInfoMemory sets
void BG_ClearWeaponDef();
bool BG_LoadWeaponTable(const char *weaponNamePostfix, void (*regWeap)(unsigned int));
void G_RegisterWeapon(unsigned int weapIndex);

// 00674310  game/g_weapon.cpp:2930 (140335D00)
void G_SetupWeaponDef()
{
	if (bg_lastParsedWeaponIndex)
		return;
	g_weaponInfoMemory = 1;
	// ClearRegisteredItems: only the first, no weapon, counts as registered
	memset(&itemRegistered[1], 0, sizeof(itemRegistered) - sizeof(itemRegistered[0]));
	itemRegistered[0] = 1;
	BG_ClearWeaponDef();
	BG_GetWeaponForFullName("defaultweapon_mp", G_GetWeaponForName_Internal);
	BG_LoadWeaponTable("_mp", G_RegisterWeapon);
}
#endif
