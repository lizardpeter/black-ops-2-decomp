// bgame/bg_weapons_util.cpp (CoDMPServer_PC: bg_weapons_util.obj)
//
// The weapon getters: each combines the weapon's base value with its up to three attachments by one of four rules
// (docs/assets/weapons.md). The Store build keeps these in the same order at 14065A440-14065CD90, each with
// BG_GetWeaponVariantDef, BG_GetWeaponDef and BG_GetWeaponAttachments inlined; its asserts are compiled out.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\bgame\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "bg_weapons_util.cpp"
#define T6_SOURCE "bgame/bg_weapons_util.cpp"

#include "bgame/bg_public.h"
#include "t6_assert.h"

// CoDMPServer_PC 00977E60 (bg_weapons_util.cpp:396): the attachment in each of the three slots, or null
void BG_GetWeaponAttachments(Weapon weapon, WeaponAttachment *(&attachmentList)[3])
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	attachmentList[0] = weapon.attachment1 ? weapVariantDef->attachments[weapon.attachment1] : nullptr;
	attachmentList[1] = weapon.attachment2 ? weapVariantDef->attachments[weapon.attachment2] : nullptr;
	attachmentList[2] = weapon.attachment3 ? weapVariantDef->attachments[weapon.attachment3] : nullptr;
}

// CoDMPServer_PC 009787F0 (bg_weapons_util.cpp:929); Store 14065A440
bool BG_IsSilenced(Weapon weapon)
{
	if (!weapon.weaponData || !weapon.weaponIdx)
		return false;
	if (BG_GetWeaponVariantDef(weapon)->bSilenced)
		return true;
	if (BG_GetWeaponVariantDef(weapon)->bIgnoreAttachments)
		return false;
	WeaponAttachment *attachmentList[3];
	BG_GetWeaponAttachments(weapon, attachmentList);
	for (int i = 0; i < 3; ++i)
	{
		if (!attachmentList[i])
			return false;
		if (attachmentList[i]->bSilenced)
			return true;
	}
	return false;
}

// CoDMPServer_PC 00978860 (bg_weapons_util.cpp:960); Store 14065A520
bool BG_IsDualMag(Weapon weapon)
{
	if (!weapon.weaponData || !weapon.weaponIdx)
		return false;
	if (BG_GetWeaponVariantDef(weapon)->bDualMag)
		return true;
	if (BG_GetWeaponVariantDef(weapon)->bIgnoreAttachments)
		return false;
	WeaponAttachment *attachmentList[3];
	BG_GetWeaponAttachments(weapon, attachmentList);
	for (int i = 0; i < 3; ++i)
	{
		if (!attachmentList[i])
			return false;
		if (attachmentList[i]->bDualMag)
			return true;
	}
	return false;
}

// CoDMPServer_PC 00979430 (bg_weapons_util.cpp:1574); Store 14065B060: the first attachment that differs from the
// default attachment wins
float BG_GetADSZoomInFrac(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	WeaponAttachment *attachments[3];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < 3 && attachments[i]; ++i)
	{
		if (bg_weaponAttachmentDefault->fAdsZoomInFrac != attachments[i]->fAdsZoomInFrac)
			return attachments[i]->fAdsZoomInFrac;
	}
	return weapVariantDef->fAdsZoomInFrac;
}

// CoDMPServer_PC 009794A0 (bg_weapons_util.cpp:1594); Store 14065B120
float BG_GetADSZoomOutFrac(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	WeaponAttachment *attachments[3];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < 3 && attachments[i]; ++i)
	{
		if (bg_weaponAttachmentDefault->fAdsZoomOutFrac != attachments[i]->fAdsZoomOutFrac)
			return attachments[i]->fAdsZoomOutFrac;
	}
	return weapVariantDef->fAdsZoomOutFrac;
}

// The base time times each attachment's scale, truncated (BG_GetFireTime and the reload times)
#define T6_SCALED_TIME(base, scaleField) \
	WeaponAttachment *attachments[3]; \
	BG_GetWeaponAttachments(weapon, attachments); \
	float scale = 1.0f; \
	for (int i = 0; i < 3 && attachments[i]; ++i) \
		scale = scale * attachments[i]->scaleField; \
	return (int)((float)(base) * scale)

// CoDMPServer_PC 009796B0 (bg_weapons_util.cpp:1678); Store 14065B1E0
int BG_GetFireTime(Weapon weapon)
{
	const WeaponDef *weapDef = BG_GetWeaponDef(weapon);
	T6_SCALED_TIME(weapDef->iFireTime, fFireTimeScale);
}

// CoDMPServer_PC 00979710 (bg_weapons_util.cpp:1698); Store 14065B2B0
int BG_GetReloadTime(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	T6_SCALED_TIME(weapVariantDef->iReloadTime, fReloadTimeScale);
}

// CoDMPServer_PC 00979770 (bg_weapons_util.cpp:1717); Store 14065B380
int BG_GetReloadEmptyTime(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	T6_SCALED_TIME(weapVariantDef->iReloadEmptyTime, fReloadEmptyTimeScale);
}

// CoDMPServer_PC 009797D0 (bg_weapons_util.cpp:1736); Store 14065B450
int BG_GetReloadAddTime(Weapon weapon)
{
	const WeaponDef *weapDef = BG_GetWeaponDef(weapon);
	T6_SCALED_TIME(weapDef->iReloadAddTime, fReloadAddTimeScale);
}

// CoDMPServer_PC 00979830 (bg_weapons_util.cpp:1755); Store 14065B520
int BG_GetReloadQuickTime(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	T6_SCALED_TIME(weapVariantDef->iReloadQuickTime, fReloadQuickTimeScale);
}

// CoDMPServer_PC 00979890 (bg_weapons_util.cpp:1774); Store 14065B5F0
int BG_GetReloadQuickEmptyTime(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	T6_SCALED_TIME(weapVariantDef->iReloadQuickEmptyTime, fReloadQuickEmptyTimeScale);
}

// CoDMPServer_PC 00979D70 (bg_weapons_util.cpp:2028); Store 14065BB40: only a stacked-fire attachment changes it
weapFireType_t BG_GetFireType(Weapon weapon)
{
	WeaponAttachment *attachments[3];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < 3 && attachments[i]; ++i)
	{
		if (attachments[i]->attachmentType == ATTACHMENT_STACKFIRE)
			return attachments[i]->fireType;
	}
	return BG_GetWeaponDef(weapon)->fireType;
}

// CoDMPServer_PC 00979E80 (bg_weapons_util.cpp:2083); Store 14065BCC0: the first attachment that has one
PenetrateType BG_GetPenetrateType(Weapon weapon)
{
	WeaponAttachment *attachments[3];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < 3 && attachments[i]; ++i)
	{
		if (attachments[i]->penetrateType != PENETRATE_TYPE_NONE)
			return attachments[i]->penetrateType;
	}
	return BG_GetWeaponDef(weapon)->penetrateType;
}

// CoDMPServer_PC 00979FD0 (bg_weapons_util.cpp:2141); Store 14065BF10
float BG_GetADSIdleAmount(Weapon weapon)
{
	const WeaponDef *weapDef = BG_GetWeaponVariantDef(weapon)->weapDef;
	WeaponAttachment *attachments[3];
	BG_GetWeaponAttachments(weapon, attachments);
	float scale = 1.0f;
	for (int attachmentIndex = 0; attachmentIndex < 3 && attachments[attachmentIndex]; ++attachmentIndex)
	{
		assert_at(0x86b, attachments[attachmentIndex]->fAdsIdleAmountScale > 0.0f);
		scale = attachments[attachmentIndex]->fAdsIdleAmountScale * scale;
	}
	return weapDef->fAdsIdleAmount * scale;
}

// CoDMPServer_PC 0097A070 (bg_weapons_util.cpp:2164); Store 14065BFD0
float BG_GetDamageRangeScale(Weapon weapon)
{
	WeaponAttachment *attachments[3];
	BG_GetWeaponAttachments(weapon, attachments);
	float scale = 1.0f;
	for (int attachmentIndex = 0; attachmentIndex < 3 && attachments[attachmentIndex]; ++attachmentIndex)
	{
		assert_at(0x87f, attachments[attachmentIndex]->fDamageRangeScale > 0.0f);
		scale = attachments[attachmentIndex]->fDamageRangeScale * scale;
	}
	return scale;
}

// CoDMPServer_PC 0097A0F0 (bg_weapons_util.cpp:2183); Store 14065C080: the def's scale when positive, else 1; the
// last attachment whose scale differs from the default attachment's replaces it
float BG_GetADSMoveSpeedScale(Weapon weapon)
{
	const WeaponDef *weapDef = BG_GetWeaponDef(weapon);
	WeaponAttachment *attachments[3];
	BG_GetWeaponAttachments(weapon, attachments);
	float scale = 1.0f;
	if (weapDef->adsMoveSpeedScale > 0.0f)
		scale = weapDef->adsMoveSpeedScale;
	for (int attachmentIndex = 0; attachmentIndex < 3 && attachments[attachmentIndex]; ++attachmentIndex)
	{
		if (attachments[attachmentIndex]->adsMoveSpeedScale != bg_weaponAttachmentDefault->adsMoveSpeedScale)
		{
			assert_at(0x89a, attachments[attachmentIndex]->adsMoveSpeedScale > 0.0f);
			scale = attachments[attachmentIndex]->adsMoveSpeedScale;
		}
	}
	return scale;
}

// CoDMPServer_PC 0097A4C0 (bg_weapons_util.cpp:2346); Store 14065C530: the first attachment that differs wins
float BG_GetHipIdleAmount(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	WeaponAttachment *attachments[3];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < 3 && attachments[i]; ++i)
	{
		if (attachments[i]->fHipIdleAmount != bg_weaponAttachmentDefault->fHipIdleAmount)
			return attachments[i]->fHipIdleAmount;
	}
	return weapVariantDef->weapDef->fHipIdleAmount;
}

// CoDMPServer_PC 00977ED0 (bg_weapons_util.cpp:407): the unique for each attachment slot. A slot whose attachment has
// no unique of its own gets the variant's first unique (attachmentUniques[0]) — except the third slot, which keeps
// the null; slots before a used one start as attachmentUniques[0].
void BG_GetWeaponAttachmentUniques(Weapon weapon, WeaponAttachmentUnique *(&attachmentUniqueList)[3])
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	attachmentUniqueList[0] = nullptr;
	attachmentUniqueList[1] = nullptr;
	if (weapon.attachment3)
	{
		attachmentUniqueList[2] = weapVariantDef->attachmentUniques[weapon.attachment3];
		attachmentUniqueList[0] = weapVariantDef->attachmentUniques[0];
		attachmentUniqueList[1] = weapVariantDef->attachmentUniques[0];
	}
	else
	{
		attachmentUniqueList[2] = nullptr;
	}
	if (weapon.attachment2)
	{
		WeaponAttachmentUnique *const *uniques = weapVariantDef->attachmentUniques;
		attachmentUniqueList[1] = uniques[weapon.attachment2] ? uniques[weapon.attachment2] : uniques[0];
		attachmentUniqueList[0] = weapVariantDef->attachmentUniques[0];
	}
	if (weapon.attachment1)
	{
		WeaponAttachmentUnique *const *uniques = weapVariantDef->attachmentUniques;
		attachmentUniqueList[0] = uniques[weapon.attachment1] ? uniques[weapon.attachment1] : uniques[0];
	}
}

// CoDMPServer_PC 00977F70 (bg_weapons_util.cpp:439)
WeaponAttachmentUnique *BG_GetAttachmentUnique(Weapon weapon, eAttachment attachment)
{
	return BG_GetWeaponVariantDef(weapon)->attachmentUniques[attachment];
}

// CoDMPServer_PC 00979950 (bg_weapons_util.cpp:1812); Store 14065B6C0: the weapon the alternate mode switches to, as a
// weapon value keeping the attachment bits. An alt-mode weapon switches back to its own altWeaponIndex; otherwise the
// first attachment unique with an alternate weapon decides.
Weapon BG_GetAltWeapon(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	Weapon alt = weapon;
	if (weapVariantDef->weapDef->inventoryType == WEAPINVENTORY_ALTMODE)
	{
		alt.weaponIdx = weapVariantDef->altWeaponIndex;
		return alt;
	}
	WeaponAttachmentUnique *attachments[3];
	BG_GetWeaponAttachmentUniques(weapon, attachments);
	if (weapVariantDef->attachmentUniques[0])
	{
		for (int i = 0; i < 3 && attachments[i]; ++i)
		{
			if (attachments[i]->altWeaponIndex)
			{
				alt.weaponIdx = attachments[i]->altWeaponIndex;
				return alt;
			}
		}
	}
	alt.weaponIdx = weapVariantDef->altWeaponIndex;
	return alt;
}

// CoDMPServer_PC 00979DC0 (bg_weapons_util.cpp:2047); Store 14065BC00: the first attachment with a positive decay
float BG_GetStackFireAccuracyDecay(Weapon weapon)
{
	WeaponAttachment *attachments[3];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < 3 && attachments[i]; ++i)
	{
		if (attachments[i]->stackFireAccuracyDecay > 0.0f)
			return attachments[i]->stackFireAccuracyDecay;
	}
	return BG_GetWeaponDef(weapon)->stackFireAccuracyDecay;
}

// CoDMPServer_PC 00979F30 (bg_weapons_util.cpp:2121); Store 14065BE50
float BG_GetADSViewKickCenterSpeed(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	WeaponAttachment *attachments[3];
	BG_GetWeaponAttachments(weapon, attachments);
	float scale = 1.0f;
	for (int attachmentIndex = 0; attachmentIndex < 3 && attachments[attachmentIndex]; ++attachmentIndex)
	{
		assert_at(0x855, attachments[attachmentIndex]->fAdsViewKickCenterSpeedScale > 0.0f);
		scale = attachments[attachmentIndex]->fAdsViewKickCenterSpeedScale * scale;
	}
	return weapVariantDef->fAdsViewKickCenterSpeed * scale;
}

// CoDMPServer_PC 0097A220 (bg_weapons_util.cpp:2231); Store 14065C260: not for an alt-mode weapon; the first unique
// whose time differs from the variant's first unique's wins
int BG_GetAltRaiseTime(Weapon weapon)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	if (weapVariantDef->weapDef->inventoryType != WEAPINVENTORY_ALTMODE)
	{
		WeaponAttachmentUnique *attachments[3];
		BG_GetWeaponAttachmentUniques(weapon, attachments);
		for (int i = 0; i < 3 && attachments[i]; ++i)
		{
			if (attachments[i]->iAltRaiseTime != weapVariantDef->attachmentUniques[0]->iAltRaiseTime)
				return attachments[i]->iAltRaiseTime;
		}
	}
	return weapVariantDef->iAltRaiseTime;
}

// CoDMPServer_PC 0097A800 (bg_weapons_util.cpp:2484); Store 14065C7E0: a weapon with no icon of its own shows its
// alternate weapon's, through the first attachment unique that has one
Material *BG_GetDpadIcon(Weapon weapon, weaponIconRatioType_t &ratio)
{
	const WeaponVariantDef *weapVariantDef = BG_GetWeaponVariantDef(weapon);
	WeaponAttachmentUnique *attachments[3];
	BG_GetWeaponAttachmentUniques(weapon, attachments);
	if (weapVariantDef->attachmentUniques[0])
	{
		for (int i = 0; i < 3 && attachments[i]; ++i)
		{
			if (attachments[i]->altWeaponIndex && !weapVariantDef->dpadIcon)
			{
				Weapon alt = {};
				alt.weaponIdx = attachments[i]->altWeaponIndex;
				weapVariantDef = BG_GetWeaponVariantDef(alt);
				break;
			}
		}
	}
	ratio = weapVariantDef->dpadIconRatio;
	return weapVariantDef->dpadIcon;
}
