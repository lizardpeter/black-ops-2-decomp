// Test mantle animation selection and turret deployment together with the real clip lookup.
#include "bgame/bg_weapons_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
struct MantleAnimTransition
{
	int upAnimIndex;
	int overAnimIndex;
	float height;
};
MantleAnimTransition s_mantleTrans[7];
WeaponVariantDef *bg_weaponVariantDefs[256];
const dvar_t *mantle_weapon_anim_height;
bool Mantle_DoAnim(const playerState_s *);
bool Mount_CanPlayerDeployTurret(playerState_s *);

extern "C" int CheckMount(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	memcpy(s_mantleTrans, image + rva[2], sizeof(s_mantleTrans));
	playerState_s ps = {};
	ps.mantleTransIndex = next() % 7;
	dvar_t threshold = {};
	threshold.type = DVAR_TYPE_FLOAT;
	threshold.current.value = next() % 3 ? next() % 64 : s_mantleTrans[ps.mantleTransIndex].height;
	mantle_weapon_anim_height = next() % 8 ? &threshold : nullptr;
	*reinterpret_cast<const dvar_t **>(image + rva[3]) = mantle_weapon_anim_height;
	if (Mantle_DoAnim(&ps) != reinterpret_cast<bool (MS *)(const playerState_s *)>(image + rva[0])(&ps))
		return 1;

	WeaponDef def = {};
	WeaponVariantDef variant = {};
	WeaponAttachmentUnique *unique[1] = {};
	WeaponAttachment *regular[1] = {};
	variant.attachmentUniques = unique;
	variant.attachments = regular;
	variant.weapDef = &def;
	bg_weaponVariantDefs[1] = &variant;
	reinterpret_cast<WeaponVariantDef **>(image + rva[4])[1] = &variant;
	ps.weapon.weaponIdx = 1;
	ps.weaponstate = next() % 64;
	ps.eFlags = next() % 4 ? 0 : next() & 0x300;
	ps.pm_flags = next() % 3 ? next() & 0x4001 : next();
	int slot = next() % 15;
	if (next() % 4)
		ps.heldWeapons[slot].weapon = ps.weapon;
	ps.ammoInClip[slot].count = int(next() % 8) - 2;
	if (Mount_CanPlayerDeployTurret(&ps) != reinterpret_cast<bool (MS *)(playerState_s *)>(image + rva[1])(&ps))
		return 2;
	return 0;
}
