// bgame/bg_weapons_def.cpp (CoDMPServer_PC: bg_weapons_def.obj)
//
// The weapon tables: a weapon value's low byte indexes bg_weaponVariantDefs. The Store build inlines both functions
// into their callers (docs/assets/weapons.md, "On the Store"), so there they have no original to compare with.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\bgame\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "bg_weapons_def.cpp"
#define T6_SOURCE "bgame/bg_weapons_def.cpp"

#include "bgame/bg_public.h"
#include "t6_assert.h"

// Assert_MyHandler(file, line, 0, "(min) <= (value) && (value) <= (max)",
//                  "value not in [min, max]\n\t%i not in [%i, %i]", value, min, max)
#define rangeassert_at(line, value, min, max) \
	rangeassert_at_(line, value, min, max, #value " not in [" #min ", " #max "]")
#define rangeassert_at_(line, value, min, max, msg) \
	do { if (!((unsigned)(value) <= (unsigned)(max)) && !Assert_MyHandler(T6_ASSERT_FILE, line, 0, \
		"(" #min ") <= (" #value ") && (" #value ") <= (" #max ")", msg "\n\t%i not in [%i, %i]", value, min, max)) \
		__debugbreak(); } while (0)
#ifdef T6_NO_ASSERTS
#undef rangeassert_at
#define rangeassert_at(...) ((void)0)
#endif

// CoDMPServer_PC 00973010 (bg_weapons_def.cpp:59)
const WeaponVariantDef *BG_GetWeaponVariantDef(Weapon weapon)
{
	rangeassert_at(0x3c, weapon.weaponIdx, 0, bg_lastParsedWeaponIndex);
	return bg_weaponVariantDefs[weapon.weaponIdx];
}

// CoDMPServer_PC 00973060 (bg_weapons_def.cpp:67)
const WeaponDef *BG_GetWeaponDef(Weapon weapon)
{
	rangeassert_at(0x48, weapon.weaponIdx, 0, bg_lastParsedWeaponIndex);
	return bg_weaponVariantDefs[weapon.weaponIdx]->weapDef;
}
