// Drive the complete reload through the weapon and attachment getters on each side.
#include "bgame/bg_weapons_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
WeaponVariantDef *bg_weaponVariantDefs[256];
const dvar_t *player_clipSizeMultiplier, *player_disableWeaponsOnVehicle;

extern "C" int CheckReload(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	WeaponDef defs[3] = {};
	WeaponVariantDef variants[3] = {};
	WeaponAttachment attachments[4] = {};
	WeaponAttachmentUnique uniques[4] = {};
	WeaponAttachment *regular[4];
	WeaponAttachmentUnique *specific[4];
	dvar_t multiplier = {}, disable = {};
	multiplier.type = DVAR_TYPE_FLOAT;
	multiplier.current.value = float(next() % 8 + 1) * 0.25f;
	disable.type = DVAR_TYPE_BOOL;
	disable.current.enabled = next() & 1;
	player_disableWeaponsOnVehicle = &disable;
	player_clipSizeMultiplier = &multiplier;
	*reinterpret_cast<const dvar_t **>(image + rva[2]) = &multiplier;
	*reinterpret_cast<const dvar_t **>(image + rva[3]) = &disable;

	for (int i = 0; i < 4; ++i)
	{
		regular[i] = &attachments[i];
		specific[i] = i && next() % 4 == 0 ? nullptr : &uniques[i];
		attachments[i].clipSizeScale = next() % 3 ? 1.0f : 1.25f;
		attachments[i].iClipSize = next() % 128;
		attachments[i].attachmentType = next() % 5 ? (eAttachment)i : ATTACHMENT_STACKFIRE;
		uniques[i].iReloadAmmoAdd = next() % 2 ? next() % 20 : 0;
		uniques[i].iReloadStartAdd = next() % 2 ? next() % 10 : 0;
	}
	for (int i = 1; i < 3; ++i)
	{
		bg_weaponVariantDefs[i] = &variants[i];
		reinterpret_cast<WeaponVariantDef **>(image + rva[1])[i] = &variants[i];
		variants[i].weapDef = &defs[i];
		variants[i].iClipSize = next() % 50 + 1;
		variants[i].attachments = regular;
		variants[i].attachmentUniques = specific;
		defs[i].bDualWield = true;
		defs[i].inventoryType = i == 1 ? WEAPINVENTORY_PRIMARY : WEAPINVENTORY_DWLEFTHAND;
		defs[i].dualWieldWeaponIndex = 3 - i;
		defs[i].fuelTankWeapon = next() % 4 == 0;
		defs[i].iReloadStartAdd = next() % 2 ? next() % 12 : 0;
		defs[i].iReloadAmmoAdd = next() % 2 ? next() % 30 : 0;
	}
	playerState_s a = {};
	a.weapon.weaponIdx = 1;
	a.weapon.attachment1 = next() % 4;
	a.weapon.attachment2 = next() % 4;
	a.weapon.attachment3 = next() % 4;
	for (int i = 1; i < 3; ++i)
	{
		int slot = i == 1 ? next() % 7 : 7 + next() % 8;
		a.heldWeapons[slot].weapon = a.weapon;
		a.heldWeapons[slot].weapon.weaponIdx = i;
		a.heldWeapons[slot].fuelTankTime = 93;
		a.ammoInClip[slot].count = next() % 64;
		a.ammoNotInClip[slot].count = next() % 4 ? next() % 120 : 0;
	}
	a.bRunLeftGun = next() & 1;
	a.weaponstate = 11 + next() % 8;
	a.weaponstateLeft = 11 + next() % 8;
	a.eFlags = next();
	a.eFlags2 = next();
	a.predictableEventSequence = seed % 256;
	for (int i = 0; i < 4; ++i)
	{
		a.predictableEvents[i] = next();
		a.predictableEventParms[i] = next();
	}
	playerState_s b = a;
	reinterpret_cast<void (MS *)(playerState_s *)>(image + rva[0])(&a);
	PM_ReloadClip(&b);
	const auto *original = reinterpret_cast<const unsigned char *>(&a);
	const auto *rebuilt = reinterpret_cast<const unsigned char *>(&b);
	for (unsigned i = 0; i < sizeof(a); ++i)
		if (original[i] != rebuilt[i])
			return i + 1;
	return 0;
}
