// Both builds look up the same eight possible attachments through the variant table.
#include "bgame/bg_weapons_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
WeaponVariantDef *bg_weaponVariantDefs[256];

extern "C" int CheckOverrides(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	auto scale = [&]() { return float(int(next() % 1000) - 100) / 311.0f; };
	WeaponDef def = {};
	WeaponVariantDef variant = {};
	Weapon weapon = {};
	WeaponAttachment attachments[8] = {};
	WeaponAttachmentUnique uniques[8] = {};
	WeaponAttachment *regular[8];
	WeaponAttachmentUnique *specific[8];
	XModel *models[8];
	weapon.weaponIdx = seed % 256;
	weapon.attachment1 = next() % 8;
	weapon.attachment2 = next() % 8;
	weapon.attachment3 = next() % 8;
	if (seed % 17 == 0)
		weapon.weaponData = 0;
	variant.weapDef = &def;
	variant.attachments = regular;
	variant.attachmentUniques = specific;
	variant.attachWorldModel = models;
	bg_weaponVariantDefs[weapon.weaponIdx] = &variant;
	reinterpret_cast<WeaponVariantDef **>(image + rva[13])[weapon.weaponIdx] = &variant;
	for (int i = 0; i < 8; ++i)
	{
		regular[i] = i && next() % 5 == 0 ? nullptr : &attachments[i];
		specific[i] = i && next() % 4 == 0 ? nullptr : &uniques[i];
		models[i] = reinterpret_cast<XModel *>(&attachments[i]);
		WeaponAttachment &a = attachments[i];
		a.sharedAmmo = next() & 1;
		a.mmsWeapon = next() & 1;
		a.mmsMaxDist = scale();
		a.bAltWeaponAdsOnly = next() & 1;
		a.fAdsTransInTimeScale = scale();
		a.fAdsTransOutTimeScale = scale();
		WeaponAttachmentUnique &u = uniques[i];
		u.bSegmentedReload = next() & 1;
		u.attachmentType = (eAttachment)i;
		u.disableBaseWeaponAttachment = next() & 1;
		u.disableBaseWeaponClip = next() & 1;
		u.overrideBaseWeaponAttachmentOffsets = next() & 1;
		u.worldModel = next() % 4 ? reinterpret_cast<XModel *>(&u) : nullptr;
		u.overlayMaterial = next() % 3 ? reinterpret_cast<Material *>(&u) : uniques[0].overlayMaterial;
		u.iFirstRaiseTime = next() % 3 ? next() : uniques[0].iFirstRaiseTime;
		u.iAltDropTime = next() % 3 ? next() : uniques[0].iAltDropTime;
		u.iReloadAmmoAdd = next() % 3 ? next() : uniques[0].iReloadAmmoAdd;
	}
	variant.mmsMaxDist = scale();
	variant.overlayMaterial = reinterpret_cast<Material *>(&def);
	variant.bIgnoreAttachments = next() % 3 == 0;
	def.inventoryType = next() % 3 ? WEAPINVENTORY_PRIMARY : WEAPINVENTORY_ALTMODE;
	def.sharedAmmo = next() % 4 == 0;
	def.bAltWeaponAdsOnly = next() % 4 == 0;
	def.bSegmentedReload = next() % 4 == 0;
	def.iFirstRaiseTime = next();
	def.iAltDropTime = next();
	def.iReloadAmmoAdd = next();

	using Flag = bool (MS *)(Weapon);
	using Int = int (MS *)(Weapon);
	using Scales = void (MS *)(Weapon, float &, float &);
	if (reinterpret_cast<Flag>(image + rva[0])(weapon) != BG_IsSharedAmmo(weapon))
		return 1;
	if (reinterpret_cast<Flag>(image + rva[1])(weapon) != BG_IsSegmentedReload(weapon))
		return 2;
	float dist = reinterpret_cast<float (MS *)(Weapon)>(image + rva[2])(weapon);
	float recon = BG_GetMMSMaxDist(weapon);
	if (memcmp(&dist, &recon, sizeof(dist)))
		return 3;
	if (reinterpret_cast<Flag>(image + rva[3])(weapon) != BG_IsAltWeaponAdsOnly(weapon))
		return 4;
	float a[2] = {}, b[2] = {};
	const int out = seed % 7 ? 1 : 0;
	reinterpret_cast<Scales>(image + rva[4])(weapon, a[0], a[out]);
	BG_GetADSTransTimeScales(weapon, b[0], b[out]);
	if (memcmp(a, b, sizeof(a)))
		return 5;
	if (reinterpret_cast<Int>(image + rva[5])(weapon) != BG_GetFirstRaiseTime(weapon))
		return 6;
	if (reinterpret_cast<Int>(image + rva[6])(weapon) != BG_GetAltDropTime(weapon))
		return 7;
	if (reinterpret_cast<Int>(image + rva[7])(weapon) != BG_GetReloadAmmoAdd(weapon))
		return 8;
	if (reinterpret_cast<Material *(MS *)(Weapon)>(image + rva[8])(weapon) != BG_GetOverlayMaterial(weapon))
		return 9;
	if (reinterpret_cast<Flag>(image + rva[9])(weapon) != BG_IsBaseWeaponAttachmentDisabled(weapon))
		return 10;
	if (reinterpret_cast<Flag>(image + rva[10])(weapon) != BG_IsBaseWeaponClipAttachmentDisabled(weapon))
		return 11;
	if (reinterpret_cast<XModel *(MS *)(Weapon)>(image + rva[11])(weapon) != BG_GetClipWorldModel(weapon))
		return 12;
	if (reinterpret_cast<eAttachment (MS *)(Weapon)>(image + rva[12])(weapon) != BG_IsOverridingBaseWeaponAttachmentOffsets(weapon))
		return 13;
	return 0;
}
