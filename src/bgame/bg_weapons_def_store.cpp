// bgame/bg_weapons_def.cpp (CoDMPServer_PC: bg_weapons_def.obj)
//
// The weapon tables' setup, Store builds.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_weapons_def.cpp"

#include "bgame/bg_weapons_store.h"
#include "universal/com_hash_store.h"
#include "t6_static.h"

extern "C" void qsort(void *base, unsigned __int64 count, unsigned __int64 size, int (*compare)(const void *, const void *));
extern "C" void *bsearch(const void *key, const void *base, unsigned __int64 count, unsigned __int64 size,
                         int (*compare)(const void *, const void *));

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

// bg_weapons_def.cpp (1406541E0; the server inlines it): a variant without a name has the hash 0
void WeaponVariantDefHash::Set(int variantIndex)
{
	index = variantIndex;
	hash = Com_HashString(bg_weaponVariantDefs[variantIndex]->szInternalName);
}

// bg_weapons_def.cpp (140654E10)
int BG_WeaponVariantNameHashCompare(const void *a, const void *b)
{
	const int left = static_cast<const WeaponVariantDefHash *>(a)->hash;
	const int right = static_cast<const WeaponVariantDefHash *>(b)->hash;
	return left > right ? 1 : left >= right ? 0 : -1;
}

// 009739B0  bg_weapons_def.cpp:487 (140654E30): no weapon for a name that isn't there
Weapon BG_FindWeaponForName(const char *name)
{
	Weapon weapon;
	weapon.weaponData = 0;
	if (!name)
		return weapon;
	const int hash = Com_HashString(name);
	if (!bg_weaponVariantNameHashTableSorted)
	{
		qsort(bg_weaponVariantNameHashTable, bg_lastParsedWeaponIndex + 1, sizeof(WeaponVariantDefHash),
		      BG_WeaponVariantNameHashCompare);
		bg_weaponVariantNameHashTableSorted = true;
	}
	const WeaponVariantDefHash *found = static_cast<const WeaponVariantDefHash *>(
	    bsearch(&hash, bg_weaponVariantNameHashTable, bg_lastParsedWeaponIndex + 1, sizeof(WeaponVariantDefHash),
	            BG_WeaponVariantNameHashCompare));
	if (found)
		weapon.weaponData = (unsigned char)found->index;
	return weapon;
}
#endif
