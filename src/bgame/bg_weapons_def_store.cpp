// bgame/bg_weapons_def.cpp (CoDMPServer_PC: bg_weapons_def.obj)
//
// The weapon tables' setup, Store builds.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_weapons_def.cpp"

#include "bgame/bg_weapons_store.h"
#include "t6_static.h"

T6_STATIC WeaponVariantDefHash bg_weaponVariantNameHashTable[256] T6_AT("", "bg_weaponVariantNameHashTable");
T6_STATIC bool bg_weaponVariantNameHashTableSorted T6_AT("", "bg_weaponVariantNameHashTableSorted");

// 009737D0  bg_weapons_def.cpp:348 (inlined in BG_ClearWeaponDef)
static void BG_InitDefaultWeaponDef()
{
	bg_weaponVariantDefs[0] = BG_LoadDefaultWeaponVariantDef();
	bg_weaponVariantNameHashTable[0].Set(0);
	bg_weaponVariantNameHashTableSorted = false;
	bg_weaponAttachmentDefault = BG_LoadDefaultWeaponAttachment();
}

// 00973850  bg_weapons_def.cpp:360 (1406546B0)
void BG_ClearWeaponDef()
{
	BG_InitDefaultWeaponDef();
	BG_ClearWeaponDefAmmo();
	BG_LoadPlayerAnimTypes();
	BG_InitWeaponStrings();
	BG_LoadWeaponMergeSupport(false);
	BG_ClearWeaponDefInternal();
}
#endif
