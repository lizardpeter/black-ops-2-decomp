// bgame/bg_weapons_load_obj.cpp: the script-visible names, inlined in the Store.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_weapons_load_obj.cpp"
#include "bgame/bg_weapons_store.h"
#include "t6_static.h"

extern const char *szWeapTypeNames[9];
extern const char *szWeapClassNames[14];
T6_STATIC const char *szWeapInventoryTypeNames[6] T6_AT("", "szWeapInventoryTypeNames");

// 00974930  bg_weapons_load_obj.cpp:1843
const char *BG_GetWeaponTypeName(weapType_t type)
{
	return szWeapTypeNames[type];
}

// 00974970  bg_weapons_load_obj.cpp:1851
const char *BG_GetWeaponClassName(weapClass_t weaponClass)
{
	return szWeapClassNames[weaponClass];
}

// 009749B0  bg_weapons_load_obj.cpp:1859
const char *BG_GetWeaponInventoryTypeName(weapInventoryType_t type)
{
	return szWeapInventoryTypeNames[type];
}
#endif
