// The Store's item pickup checks, including ammo pools, alternate weapons and Scavenger.
#include "bgame/bg_weapons_store.h"
#include "game_mp/g_local_mp.h"

#define MS __attribute__((ms_abi))
WeaponVariantDef *bg_weaponVariantDefs[256];
WeaponAttachment *bg_weaponAttachmentDefault;
const dvar_t *throwback_enabled;
int BG_PlayerTouchesItem(const playerState_s *ps, const entityState_s *item, int atTime);
bool WeaponEntCanBeGrabbed(const entityState_s *ent, const playerState_s *ps, int touched, Weapon weapon);
int BG_CanItemBeGrabbed(const entityState_s *ent, const playerState_s *ps, int touched);

extern "C" int CheckPickup(unsigned char *image, const unsigned *rva, unsigned seed)
{
	unsigned state = seed;
	auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
	playerState_s ps = {};
	entityState_s ent = {};
	trajectory_t &tr = ent.lerp.pos;
	const int types[] = {0, 1, 3, 4, 8, 9, 10, 11, 12, 14};
	tr.trType = types[next() % 10];
	tr.trTime = next() % 1000;
	tr.trDuration = next() % 1500;
	const int atTime = next() % 2000;
	for (int i = 0; i < 3; ++i)
	{
		tr.trBase[i] = float(int(next() % 401) - 200);
		tr.trDelta[i] = float(int(next() % 61) - 30);
		ps.origin[i] = tr.trBase[i] + (i == 2 ? int(next() % 111) - 90 : int(next() % 79) - 39);
	}
	using Touch = int MS (*)(const playerState_s *, const entityState_s *, int);
	if (BG_PlayerTouchesItem(&ps, &ent, atTime) != reinterpret_cast<Touch>(image + rva[0])(&ps, &ent, atTime))
		return 1;

	WeaponDef defs[8] = {};
	WeaponVariantDef variants[8] = {};
	WeaponAttachment attachments[2] = {};
	WeaponAttachment *regular[2] = {&attachments[0], &attachments[1]};
	WeaponAttachmentUnique *specific[2] = {};
	dvar_t enabled = {};
	enabled.type = DVAR_TYPE_BOOL;
	enabled.current.enabled = next() & 1;
	throwback_enabled = next() % 4 ? &enabled : nullptr;
	*reinterpret_cast<const dvar_t **>(image + rva[3]) = throwback_enabled;
	bg_weaponAttachmentDefault = regular[0];
	*reinterpret_cast<WeaponAttachment **>(image + rva[5]) = bg_weaponAttachmentDefault;
	attachments[1].perks[1] = next();
	for (int i = 0; i < 8; ++i)
	{
		bg_weaponVariantDefs[i] = &variants[i];
		reinterpret_cast<WeaponVariantDef **>(image + rva[4])[i] = &variants[i];
		variants[i].weapDef = &defs[i];
		variants[i].attachments = regular;
		variants[i].attachmentUniques = specific;
		variants[i].perks[1] = next();
		variants[i].szAmmoName = next() % 4 ? "ammo" : "";
		variants[i].altWeaponIndex = next() % 3 ? next() % 8 : 0;
		defs[i].weapClass = next() % 2 ? WEAPCLASS_GRENADE : WEAPCLASS_PISTOL;
		defs[i].offhandClass = next() % 5;
		defs[i].inventoryType = next() % 4 ? WEAPINVENTORY_PRIMARY : WEAPINVENTORY_ALTMODE;
		defs[i].bThrowBack = next() & 1;
		defs[i].iSharedAmmoCapIndex = -1;
		defs[i].iMaxAmmo = next() % 16;
	}
	auto weapon = [&]() {
		Weapon w = {};
		w.weaponIdx = next() % 8;
		w.attachment1 = next() & 1;
		return w;
	};
	ps.weapon = weapon();
	ps.pm_type = next() % 11;
	ps.offhandSecondary = next() % 2;
	ps.perks[1] = next();
	ps.weapFlags = next() % 5 ? 0 : 0x80;
	ps.clientNum = next() % 5;
	ent.clientNum = next() % 5;
	ent.eType = next() & 1 ? ET_MISSILE : ET_ITEM;
	ent.lerp.eFlags2 = next();
	ent.weapon = weapon();
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
	{
		if (next() % 3 == 0)
			ps.heldWeapons[i].weapon = weapon();
		ps.ammoNotInClip[i].count = next() % 20;
	}
	const int touched = next() & 1;
	using Grab = bool MS (*)(const entityState_s *, const playerState_s *, int, Weapon);
	using Item = int MS (*)(const entityState_s *, const playerState_s *, int);
	if (WeaponEntCanBeGrabbed(&ent, &ps, touched, ent.weapon) !=
	    reinterpret_cast<Grab>(image + rva[1])(&ent, &ps, touched, ent.weapon))
		return 2;
	if (BG_CanItemBeGrabbed(&ent, &ps, touched) != reinterpret_cast<Item>(image + rva[2])(&ent, &ps, touched))
		return 3;
	return 0;
}
