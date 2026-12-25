// bgame/bg_weapons_ammo.cpp (CoDMPServer_PC: bg_weapons_ammo.obj)
//
// A player's ammunition: which held weapon a weapon's rounds are counted under, and how many there are. Store builds.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_weapons_ammo.cpp"

#include "bgame/bg_weapons_store.h"
#include "t6_static.h"

#include <emmintrin.h>

T6_STATIC WeaponVariantDef *bg_weapAmmoTypes[256] T6_AT("", "bg_weapAmmoTypes");
T6_STATIC unsigned int bg_numAmmoTypes T6_AT("", "bg_numAmmoTypes");
T6_STATIC WeaponDef *bg_sharedAmmoCaps[256] T6_AT("", "bg_sharedAmmoCaps");
T6_STATIC unsigned int bg_numSharedAmmoCaps T6_AT("", "bg_numSharedAmmoCaps");
T6_STATIC WeaponVariantDef *bg_weapClips[256] T6_AT("", "bg_weapClips");
T6_STATIC unsigned int bg_numWeapClips T6_AT("", "bg_numWeapClips");

// Inlined: a charge-shot weapon's variants share the ammunition of the first, which each points towards by a negative
// iVariantCount.
static Weapon FirstChargeShotVariant(const WeaponVariantDef *weapVariantDef, Weapon weapon)
{
	while (weapVariantDef->iVariantCount < 0)
	{
		weapon.weaponIdx = -weapVariantDef->iVariantCount;
		weapVariantDef = BG_GetWeaponVariantDef(weapon);
	}
	return weapon;
}

// Inlined, from bg_weapons_util.cpp:881.
static bool BG_IsLeftHandWeapon(const WeaponDef *weapDef)
{
	return weapDef->inventoryType == WEAPINVENTORY_DWLEFTHAND || weapDef->playerAnimType == 1;
}

// 00970780  bg_weapons_ammo.cpp:41 (140651CD0)
const Weapon BG_GetWeaponForAmmoClip(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	const WeaponDef *weapDef = weapVariantDef->weapDef;
	Weapon ammoWeapon = weapon;
	if (weapDef->inventoryType == WEAPINVENTORY_ALTMODE && !weapVariantDef->bIgnoreAttachments && !weapDef->bDualWield)
		ammoWeapon = BG_GetAltWeapon(weapon);
	if (BG_GetFireType(weapon) == WEAPON_FIRETYPE_CHARGESHOT)
		ammoWeapon = FirstChargeShotVariant(weapVariantDef, ammoWeapon);
	return ammoWeapon;
}

// 00970810  bg_weapons_ammo.cpp:66 (140651D50)
const Weapon BG_GetWeaponForAmmoPool(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	const WeaponDef *weapDef = weapVariantDef->weapDef;
	Weapon ammoWeapon = weapon;
	if (weapDef->inventoryType == WEAPINVENTORY_ALTMODE && !weapVariantDef->bIgnoreAttachments)
		ammoWeapon = BG_GetAltWeapon(weapon);
	if (BG_IsDualWield(weapon) && BG_IsLeftHandWeapon(weapDef))
		ammoWeapon = BG_GetDualWieldWeapon(weapon);
	if (BG_GetFireType(weapon) == WEAPON_FIRETYPE_CHARGESHOT)
		ammoWeapon = FirstChargeShotVariant(weapVariantDef, ammoWeapon);
	return ammoWeapon;
}

// 00971020  bg_weapons_ammo.cpp:337 (inlined in BG_ClearWeaponDef 1406546B0)
void BG_ClearWeaponDefAmmo()
{
	bg_weapAmmoTypes[0] = BG_LoadDefaultWeaponVariantDef();
	bg_numAmmoTypes = 1;
	bg_sharedAmmoCaps[0] = bg_weapAmmoTypes[0]->weapDef;
	bg_numSharedAmmoCaps = 1;
	bg_weapClips[0] = bg_weapAmmoTypes[0];
	bg_numWeapClips = 1;
}

// 009714C0  bg_weapons_ammo.cpp:932 (140653380)
int BG_GetClipSize(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	float scale = Dvar_GetFloat(player_clipSizeMultiplier);
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && attachments[i]; ++i)
	{
		if (attachments[i]->attachmentType == ATTACHMENT_STACKFIRE)
			return attachments[i]->iClipSize;
		scale *= attachments[i]->clipSizeScale;
	}
	int clipSize = weapVariantDef->iClipSize;
	if (clipSize > 1)
	{
		// to the nearest: floorf as the Store inlines it, so a size no int holds stays what the conversion makes of it
		const float size = (float)clipSize * scale + 0.5f;
		clipSize = _mm_cvttss_si32(_mm_set_ss(size));
		if (clipSize != (int)0x80000000 && (float)clipSize != size)
			clipSize = _mm_cvttss_si32(_mm_set_ss((float)(clipSize - (_mm_movemask_ps(_mm_set1_ps(size)) & 1))));
		if (clipSize < 1)
			clipSize = 1;
	}
	return clipSize;
}

// 009715B0  bg_weapons_ammo.cpp:966 (inlined)
int BG_GetAmmoInClip(const playerState_s *ps, Weapon weapon)
{
	const Weapon ammoWeapon = BG_GetWeaponForAmmoClip(weapon);
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
	{
		if (ps->heldWeapons[i].weapon.weaponData == ammoWeapon.weaponData)
			return ps->ammoInClip[i].count;
	}
	return 0;
}

// 00971610  bg_weapons_ammo.cpp:983 (inlined)
int BG_GetAmmoNotInClip(const playerState_s *ps, Weapon weapon)
{
	const Weapon ammoWeapon = BG_GetWeaponForAmmoPool(weapon);
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
	{
		if (ps->heldWeapons[i].weapon.weaponData == ammoWeapon.weaponData)
			return ps->ammoNotInClip[i].count;
	}
	return 0;
}

// 00971C60  bg_weapons_ammo.cpp:898 (140653280)
int PM_WeaponAmmoAvailable(playerState_s *ps)
{
	return BG_GetAmmoInClip(ps, ps->bRunLeftGun ? BG_GetDualWieldWeapon(ps->weapon) : ps->weapon);
}

// 00971C90  bg_weapons_ammo.cpp:913 (inlined in Crawl_State_Out 14064E8E0)
int PM_WeaponClipEmpty(playerState_s *ps)
{
	return !BG_GetWeaponDef(ps->weapon)->unlimitedAmmo && !PM_WeaponAmmoAvailable(ps);
}

// 00971A90  bg_weapons_ammo.cpp:758 (140652D70)
int BG_WeaponAmmo(const playerState_s *ps, Weapon weapon)
{
	const int notInClip = BG_GetAmmoNotInClip(ps, weapon);
	return BG_GetAmmoInClip(ps, weapon) + notInClip;
}
#endif
