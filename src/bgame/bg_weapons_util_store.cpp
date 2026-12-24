// bgame/bg_weapons_util.cpp (CoDMPServer_PC: bg_weapons_util.obj)
//
// The weapon getters that are reconstructed for the Store builds alone; bg_weapons_util.cpp has those of every build.
#ifdef T6_STORE

#include "bgame/bg_weapons_store.h"

// 00978790  bg_weapons_util.cpp:900 (14065A370)
bool BG_IsDualWield(Weapon weapon)
{
	if (!weapon.weaponData || !weapon.weaponIdx)
		return false;
	if (BG_GetWeaponDef(weapon)->bDualWield)
		return true;
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && attachments[i]; ++i)
	{
		if (attachments[i]->bDualWield)
			return true;
	}
	return false;
}

// 009799E0  bg_weapons_util.cpp:1852 (14065B7C0)
//
// The other gun of a pair: the first attachment's that names one, else the weapon's own. An alt-mode weapon's
// attachments have no say.
Weapon BG_GetDualWieldWeapon(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	const WeaponDef *weapDef = weapVariantDef->weapDef;
	unsigned int index = weapDef->dualWieldWeaponIndex;
	if (weapDef->inventoryType != WEAPINVENTORY_ALTMODE)
	{
		WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
		BG_GetWeaponAttachmentUniques(weapon, uniques);
		if (weapVariantDef->attachmentUniques[0])
		{
			for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
			{
				if (uniques[i]->dualWieldWeaponIndex)
				{
					index = uniques[i]->dualWieldWeaponIndex;
					break;
				}
			}
		}
	}
	weapon.weaponIdx = index;
	return weapon;
}

// 00979AD0  bg_weapons_util.cpp:1918 (14065B990)
//
// Unlike the other getters it goes on after an empty attachment slot.
bool BG_IsAltWeaponDisableSwitching(Weapon weapon)
{
	if (!weapon.weaponData || !weapon.weaponIdx)
		return false;
	if (BG_GetWeaponDef(weapon)->bAltWeaponDisableSwitching)
		return true;
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS; ++i)
	{
		if (attachments[i] && attachments[i]->bAltWeaponDisableSwitching)
			return true;
	}
	return false;
}

// 00979ED0  bg_weapons_util.cpp:2101 (14065BD80)
//
// Adds the perks the weapon and its attachments give.
void BG_GetPerks(Weapon weapon, unsigned int *perks)
{
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachments);
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	perks[0] |= weapVariantDef->perks[0];
	perks[1] |= weapVariantDef->perks[1];
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && attachments[i]; ++i)
	{
		perks[0] |= attachments[i]->perks[0];
		perks[1] |= attachments[i]->perks[1];
	}
}

// 009788D0  bg_weapons_util.cpp:992 (14065A600)
bool BG_IsLaserSight(Weapon weapon)
{
	if (!weapon.weaponData || !weapon.weaponIdx)
		return false;
	if (BG_GetWeaponDef(weapon)->laserSight)
		return true;
	if (BG_GetWeaponVariantDef(weapon)->bIgnoreAttachments)
		return false;
	WeaponAttachment *attachmentList[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachmentList);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && attachmentList[i]; ++i)
	{
		if (attachmentList[i]->laserSight)
			return true;
	}
	return false;
}

// 0097A790  bg_weapons_util.cpp:2459 (14065C6F0): the first attachment's that isn't the one the weapon has without any
weapOverlayReticle_t BG_GetOverlayReticle(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	WeaponAttachmentUnique *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, attachments);
	const WeaponAttachmentUnique *base = weapVariantDef->attachmentUniques[0];
	if (base)
	{
		for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && attachments[i]; ++i)
		{
			if (base->overlayReticle != attachments[i]->overlayReticle)
				return (weapOverlayReticle_t)attachments[i]->overlayReticle;
		}
	}
	return (weapOverlayReticle_t)BG_GetWeaponDef(weapon)->overlayReticle;
}
#endif
