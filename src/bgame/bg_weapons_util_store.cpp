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

// 009789D0  bg_weapons_util.cpp:1066 (14065A6E0)
bool BG_IsSharedAmmo(Weapon weapon)
{
	if (!weapon.weaponIdx)
		return false;
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(weapon);
	if (variant->weapDef->sharedAmmo)
		return true;
	if (variant->bIgnoreAttachments)
		return false;
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && attachments[i]; ++i)
		if (attachments[i]->sharedAmmo)
			return true;
	return false;
}

// 00978A40  bg_weapons_util.cpp:1099 (14065A7C0)
bool BG_IsSegmentedReload(Weapon weapon)
{
	if (!weapon.weaponIdx)
		return false;
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(weapon);
	if (variant->weapDef->bSegmentedReload)
		return true;
	if (variant->bIgnoreAttachments)
		return false;
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
		if (uniques[i]->bSegmentedReload)
			return true;
	return false;
}

// 00978B10  bg_weapons_util.cpp:1215 (14065A8D0)
float BG_GetMMSMaxDist(Weapon weapon)
{
	if (!weapon.weaponIdx)
		return 1.0f;
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachments);
	for (const WeaponAttachment *attachment : attachments)
		if (attachment && attachment->mmsWeapon)
			return attachment->mmsMaxDist;
	return BG_GetWeaponVariantDef(weapon)->mmsMaxDist;
}

// 00979A70  bg_weapons_util.cpp:1893 (14065B8C0)
bool BG_IsAltWeaponAdsOnly(Weapon weapon)
{
	if (!weapon.weaponIdx)
		return false;
	if (BG_GetWeaponDef(weapon)->bAltWeaponAdsOnly)
		return true;
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachments);
	for (const WeaponAttachment *attachment : attachments)
		if (attachment && attachment->bAltWeaponAdsOnly)
			return true;
	return false;
}

// 00979C10  bg_weapons_util.cpp:1983 (14065BA60)
void BG_GetADSTransTimeScales(Weapon weapon, float &inScale, float &outScale)
{
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachments);
	inScale = 1.0f;
	outScale = 1.0f;
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && attachments[i]; ++i)
	{
		const float out = attachments[i]->fAdsTransOutTimeScale * outScale;
		inScale *= attachments[i]->fAdsTransInTimeScale;
		outScale = out;
	}
}

// These getters take the first attachment whose value differs from the default unique. B0525: if any
// unique is present the comparison assumes the weapon also has a default one.
static int FirstAttachmentOverride(Weapon weapon, int WeaponAttachmentUnique::*field, int fallback)
{
	const WeaponAttachmentUnique *base = BG_GetWeaponVariantDef(weapon)->attachmentUniques[0];
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
		if (uniques[i]->*field != base->*field)
			return uniques[i]->*field;
	return fallback;
}

// 0097A1B0  bg_weapons_util.cpp:2210 (14065C170)
int BG_GetFirstRaiseTime(Weapon weapon)
{
	return FirstAttachmentOverride(weapon, &WeaponAttachmentUnique::iFirstRaiseTime, BG_GetWeaponDef(weapon)->iFirstRaiseTime);
}

// 0097A290  bg_weapons_util.cpp:2256 (14065C350)
int BG_GetAltDropTime(Weapon weapon)
{
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	if (def->inventoryType == WEAPINVENTORY_ALTMODE)
		return def->iAltDropTime;
	return FirstAttachmentOverride(weapon, &WeaponAttachmentUnique::iAltDropTime, def->iAltDropTime);
}

// 0097A300  bg_weapons_util.cpp:2281 (14065C440)
int BG_GetReloadAmmoAdd(Weapon weapon)
{
	return FirstAttachmentOverride(weapon, &WeaponAttachmentUnique::iReloadAmmoAdd, BG_GetWeaponDef(weapon)->iReloadAmmoAdd);
}

// 0097A370  bg_weapons_util.cpp:2303 (inlined in PM_ReloadClip 140652E20)
int BG_GetReloadStartAdd(Weapon weapon)
{
	return FirstAttachmentOverride(weapon, &WeaponAttachmentUnique::iReloadStartAdd, BG_GetWeaponDef(weapon)->iReloadStartAdd);
}

// 0097A690  bg_weapons_util.cpp:2411 (14065C600)
Material *BG_GetOverlayMaterial(Weapon weapon)
{
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(weapon);
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	const WeaponAttachmentUnique *base = variant->attachmentUniques[0];
	if (base)
	{
		for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
			if (uniques[i]->overlayMaterial != base->overlayMaterial)
				return uniques[i]->overlayMaterial;
	}
	return variant->overlayMaterial;
}

// 0097A960  bg_weapons_util.cpp:2549 (14065C900)
bool BG_IsBaseWeaponAttachmentDisabled(Weapon weapon)
{
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
		if (uniques[i]->disableBaseWeaponAttachment)
			return true;
	return false;
}

// 0097A9A0  bg_weapons_util.cpp:2566 (14065C9E0)
bool BG_IsBaseWeaponClipAttachmentDisabled(Weapon weapon)
{
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
		if (uniques[i]->disableBaseWeaponClip)
			return true;
	return false;
}

// 0097A9E0  bg_weapons_util.cpp:2583 (14065CAC0)
XModel *BG_GetClipWorldModel(Weapon weapon)
{
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
		if (uniques[i]->disableBaseWeaponClip)
			return uniques[i]->worldModel;
	return BG_GetWeaponVariantDef(weapon)->attachWorldModel[6];
}

// 0097AA30  bg_weapons_util.cpp:2604 (14065CBA0)
eAttachment BG_IsOverridingBaseWeaponAttachmentOffsets(Weapon weapon)
{
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
		if (uniques[i]->overrideBaseWeaponAttachmentOffsets)
			return uniques[i]->attachmentType;
	return (eAttachment)0;
}

// 00977F90  bg_weapons_util.cpp:505 (140659940)
TracerDef *BG_TracerType(Weapon weapon, bool friendly)
{
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	TracerDef *tracer = !friendly && def->enemyTracerType ? def->enemyTracerType : def->tracerType;
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
	{
		if (!friendly && uniques[i]->enemyTracerType)
			return uniques[i]->enemyTracerType;
		if (uniques[i]->tracerType)
			return uniques[i]->tracerType;
	}
	return tracer;
}

// 00978110  bg_weapons_util.cpp:638 (140659A60). Empty slots contribute nothing, including the default unique.
void BG_GetAttachmentAnimationOverrideMask(Weapon weapon, int (*overrideMask)[3])
{
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(weapon);
	const unsigned indices[] = {weapon.attachment1, weapon.attachment2, weapon.attachment3};
	for (int i = 0; i < 3; ++i)
	{
		(*overrideMask)[i] = 0;
		for (unsigned index : indices)
			if (index && variant->attachmentUniques[index])
				(*overrideMask)[i] |= variant->attachmentUniques[index]->animationOverrides[i];
	}
}

// 00978B80  bg_weapons_util.cpp:1243 (14065A9B0). Each end can come from a different attachment.
void BG_GetADSDofStartEnd(Weapon weapon, float *start, float *end)
{
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(weapon);
	*start = variant->weapDef->adsDofStart;
	*end = variant->weapDef->adsDofEnd;
	if (!variant->attachments[0])
		return;
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	const WeaponAttachmentUnique *base = variant->attachmentUniques[0];  // B0525
	for (const WeaponAttachmentUnique *unique : uniques)
	{
		if (unique && unique->adsDofStart != base->adsDofStart)
		{
			*start = unique->adsDofStart;
			break;
		}
	}
	for (const WeaponAttachmentUnique *unique : uniques)
	{
		if (unique && unique->adsDofEnd != base->adsDofEnd)
		{
			*end = unique->adsDofEnd;
			break;
		}
	}
}

unsigned int SND_FindAliasId(const char *name);

// 00978C70  bg_weapons_util.cpp:1289 (14065AAF0)
unsigned int BG_GetOverriddenSound(Weapon weapon, const WeaponVariantDef *variant, eAttachmentOverrideSounds sound,
                                   const char *defaultSound)
{
	// The Store indexes these fields through the offset table at 1408E3138.
	static const char *WeaponAttachmentUnique::*const fields[NUM_ATTACHMENT_OVERRIDE_SOUNDS] = {
		&WeaponAttachmentUnique::fireSound, &WeaponAttachmentUnique::fireSoundPlayer,
		&WeaponAttachmentUnique::fireLoopSound, &WeaponAttachmentUnique::fireLoopSoundPlayer,
		&WeaponAttachmentUnique::fireLoopEndSound, &WeaponAttachmentUnique::fireLoopEndSoundPlayer,
		&WeaponAttachmentUnique::fireStartSound, &WeaponAttachmentUnique::fireStopSound,
		&WeaponAttachmentUnique::fireStartSoundPlayer, &WeaponAttachmentUnique::fireStopSoundPlayer,
		&WeaponAttachmentUnique::fireLastSound, &WeaponAttachmentUnique::fireLastSoundPlayer,
	};
	const WeaponVariantDef *current = BG_GetWeaponVariantDef(weapon);
	if (!variant->attachments[0] || current->bIgnoreAttachments)
		return SND_FindAliasId(defaultSound);
	const WeaponAttachmentUnique *base = variant->attachmentUniques[0];  // B0525
	const unsigned mask = 1u << sound;
	if (base->soundOverrides & mask)
	{
		// A silencer overrides even an earlier attachment in the weapon.
		if ((!current->attachments[0] && (current->iAttachments & (1 << ATTACHMENT_SILENCER))) ||
		    weapon.attachment1 == ATTACHMENT_SILENCER || weapon.attachment2 == ATTACHMENT_SILENCER ||
		    weapon.attachment3 == ATTACHMENT_SILENCER)
		{
			const WeaponAttachmentUnique *silencer = variant->attachmentUniques[ATTACHMENT_SILENCER];
			if (silencer && silencer != base && (silencer->soundOverrides & mask))
				return SND_FindAliasId(silencer->*fields[sound]);
		}
		WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
		BG_GetWeaponAttachmentUniques(weapon, uniques);
		for (const WeaponAttachmentUnique *unique : uniques)
			if (unique && unique != base && (unique->soundOverrides & mask))
				return SND_FindAliasId(unique->*fields[sound]);
	}
	return SND_FindAliasId(defaultSound);
}

// 00978EF0  bg_weapons_util.cpp:1383 (14065AC90)
const FxEffectDef *BG_GetOverriddenEffect(Weapon weapon, const WeaponVariantDef *variant, eAttachmentOverrideEffects effect,
                                          const FxEffectDef *defaultEffect)
{
	if (!variant->attachments[0])
		return defaultEffect;
	const WeaponAttachmentUnique *base = variant->attachmentUniques[0];  // B0525
	const unsigned mask = 1u << effect;
	if (base->effectOverrides & mask)
	{
		WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
		BG_GetWeaponAttachmentUniques(weapon, uniques);
		for (const WeaponAttachmentUnique *unique : uniques)
		{
			if (unique && unique != base && (unique->effectOverrides & mask))
				return effect == ATTACHMENT_OVERRIDE_EFFECT_VIEW_FLASH ? unique->viewFlashEffect : unique->worldFlashEffect;
		}
	}
	return defaultEffect;
}

// 0097AB50  bg_weapons_util.cpp:2635 (14065CC80)
void BG_GetLeftHandIK(Weapon weapon, const float **offset, const float **rotation)
{
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
	{
		if (uniques[i]->bOverrideLeftHandIK)
		{
			*offset = uniques[i]->ikLeftHandOffset.v;
			*rotation = uniques[i]->ikLeftHandRotation.v;
			return;
		}
	}
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(weapon);
	*offset = variant->ikLeftHandOffset.v;
	*rotation = variant->ikLeftHandRotation.v;
}

// 0097ABD0  bg_weapons_util.cpp:2660 (14065CD90)
void BG_GetLeftHandProneIK(Weapon weapon, const float **offset, const float **rotation)
{
	WeaponAttachmentUnique *uniques[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachmentUniques(weapon, uniques);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && uniques[i]; ++i)
	{
		if (uniques[i]->bOverrideLeftHandProneIK)
		{
			*offset = uniques[i]->ikLeftHandProneOffset.v;
			*rotation = uniques[i]->ikLeftHandProneRotation.v;
			return;
		}
	}
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(weapon);
	if (variant->bUsingLeftHandProneIK)
	{
		*offset = variant->ikLeftHandProneOffset.v;
		*rotation = variant->ikLeftHandProneRotation.v;
	}
	else
		BG_GetLeftHandIK(weapon, offset, rotation);
}
#endif
