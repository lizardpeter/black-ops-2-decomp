// bgame/bg_weapons_ammo.cpp (CoDMPServer_PC: bg_weapons_ammo.obj)
//
// A player's ammunition: which held weapon a weapon's rounds are counted under, and how many there are. Store builds.
#ifdef T6_STORE
#define T6_SOURCE "bgame/bg_weapons_ammo.cpp"

#include "bgame/bg_weapons_store.h"
#include "t6_static.h"

#include <emmintrin.h>
#include <string.h>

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

// The attachment-index tables scan 63 entries. The Store unrolls them by 7 for ammo and by 9 for clips.
static constexpr int ATTACHMENT_SLOTS = 63;

// 00970A30  bg_weapons_ammo.cpp:143 (140651E10)
void BG_SetupWeaponAttachmentsAmmoIndexes(Weapon weapon, WeaponDef *weapDef, WeaponVariantDef *weapVarDef)
{
	if (weapDef->inventoryType == WEAPINVENTORY_ALTMODE)
		return;
	for (int i = 0; i < ATTACHMENT_SLOTS; ++i)
	{
		WeaponAttachmentUnique *unique = weapVarDef->attachmentUniques[i];
		if (!unique || !weapVarDef->attachments[i]->sharedAmmo)
			continue;
		unsigned int j = 0;
		while (j < bg_numAmmoTypes && strcmp(bg_weapAmmoTypes[j]->szAmmoName, weapVarDef->szAmmoName))
			++j;
		if (j < bg_numAmmoTypes)
			unique->iAmmoIndex = j;
		else if ((unsigned int)unique->iAmmoIndex >= bg_numAmmoTypes || bg_weapAmmoTypes[unique->iAmmoIndex] != weapVarDef)
		{
			// B0524: the server asserts that this still fits in bg_weapAmmoTypes.
			unique->iAmmoIndex = bg_numAmmoTypes;
			bg_weapAmmoTypes[bg_numAmmoTypes++] = weapVarDef;
		}
	}
}

// 00970EF0  bg_weapons_ammo.cpp:279 (1406522E0)
void BG_SetupWeaponAttachmentsClipIndexes(Weapon weapon, WeaponDef *weapDef, WeaponVariantDef *weapVarDef)
{
	if (weapDef->inventoryType == WEAPINVENTORY_ALTMODE)
		return;
	WeaponAttachmentUnique *base = weapVarDef->attachmentUniques[0];
	for (int i = 0; i < ATTACHMENT_SLOTS; ++i)
	{
		const WeaponAttachment *attachment = weapVarDef->attachments[i];
		if (!attachment || (attachment->iClipSize == weapVarDef->attachments[0]->iClipSize && attachment->clipSizeScale == 1.0f))
			continue;
		WeaponAttachmentUnique *unique = weapVarDef->attachmentUniques[i];
		if (!unique || unique == base)
			continue;
		if ((unsigned int)unique->iClipIndex >= bg_numWeapClips || bg_weapClips[unique->iClipIndex] != weapVarDef)
		{
			// B0524: no capacity check on this table either.
			unique->iClipIndex = bg_numWeapClips;
			bg_weapClips[bg_numWeapClips++] = weapVarDef;
		}
	}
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

// 00971670  bg_weapons_ammo.cpp:550 (140652700)
int BG_GetAmmoPlayerMax(const playerState_s *ps, Weapon weapon, Weapon weaponToSkip)
{
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	const Weapon pool = BG_GetWeaponForAmmoPool(weapon);
	if (def->iSharedAmmoCapIndex >= 0)
		return bg_sharedAmmoCaps[def->iSharedAmmoCapIndex]->iSharedAmmoCap;
	if (def->bClipOnly)
		return BG_GetClipSize(weapon);

	int total = 0;
	for (const PlayerHeldWeapon &held : ps->heldWeapons)
	{
		const Weapon other = held.weapon;
		if (other.weaponData == weaponToSkip.weaponData)
			continue;
		const WeaponDef *otherDef = BG_GetWeaponDef(other);
		if (BG_GetWeaponForAmmoPool(other).weaponData != pool.weaponData)
			continue;
		if (otherDef->inventoryType == WEAPINVENTORY_ALTMODE && weaponToSkip.weaponIdx
		    && BG_GetAltWeapon(other).weaponIdx == weaponToSkip.weaponIdx)
			continue;
		if (otherDef->iSharedAmmoCapIndex >= 0)
			return bg_sharedAmmoCaps[otherDef->iSharedAmmoCapIndex]->iSharedAmmoCap;
		total += otherDef->iMaxAmmo * (otherDef->ammoCountClipRelative ? BG_GetClipSize(other) : 1);
	}
	return total;
}

static int AmmoSlot(const playerState_s *ps, Weapon weapon)
{
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
		if (ps->heldWeapons[i].weapon.weaponData == weapon.weaponData)
			return i;
	return -1;
}

// Both shared-cap paths count the same reserve, once per clip or pool. Slot zero already appears to have
// been counted because the two arrays use zero for a vacant entry (B0520).
static int SharedAmmoReserve(const playerState_s *ps, int capIndex)
{
	int pools[NUM_HELD_WEAPONS] = {};
	int clips[NUM_HELD_WEAPONS] = {};
	int total = 0;
	for (const PlayerHeldWeapon &held : ps->heldWeapons)
	{
		const Weapon weapon = held.weapon;
		if (!weapon.weaponIdx)
			continue;
		const WeaponDef *def = BG_GetWeaponDef(weapon);
		if (def->iSharedAmmoCapIndex != capIndex)
			continue;
		const bool clip = def->bClipOnly;
		const int slot = AmmoSlot(ps, clip ? BG_GetWeaponForAmmoClip(weapon) : BG_GetWeaponForAmmoPool(weapon));
		int *seen = clip ? clips : pools;
		int i = 0;
		while (i < NUM_HELD_WEAPONS && seen[i] != slot)
			++i;
		if (i != NUM_HELD_WEAPONS)
			continue;
		for (i = 0; i < NUM_HELD_WEAPONS; ++i)
		{
			if (!seen[i])
			{
				seen[i] = slot;
				break;
			}
		}
		if (slot >= 0)
			total += clip ? ps->ammoInClip[slot].count : ps->ammoNotInClip[slot].count;
	}
	return total;
}

// 00971770  bg_weapons_ammo.cpp:622 (140652860)
int BG_GetMaxPickupableAmmo(const playerState_s *ps, Weapon weapon)
{
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	if (def->iSharedAmmoCapIndex >= 0)
		return bg_sharedAmmoCaps[def->iSharedAmmoCapIndex]->iSharedAmmoCap - SharedAmmoReserve(ps, def->iSharedAmmoCapIndex);
	if (def->bClipOnly)
	{
		int rounds = BG_GetAmmoInClip(ps, weapon);
		return BG_GetClipSize(weapon) - rounds;
	}
	int maxAmmo = BG_GetAmmoPlayerMax(ps, weapon, Weapon{});
	return maxAmmo - BG_GetAmmoNotInClip(ps, weapon);
}

// 00971910  bg_weapons_ammo.cpp:689 (140652B10)
int BG_GetTotalAmmoReserve(const playerState_s *ps, Weapon weapon)
{
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	if (def->iSharedAmmoCapIndex >= 0)
		return SharedAmmoReserve(ps, def->iSharedAmmoCapIndex);
	return def->bClipOnly ? BG_GetAmmoInClip(ps, weapon) : BG_GetAmmoNotInClip(ps, weapon);
}

// 00971A90  bg_weapons_ammo.cpp:758 (140652D70)
int BG_WeaponAmmo(const playerState_s *ps, Weapon weapon)
{
	const int reserve = BG_GetAmmoNotInClip(ps, weapon);
	return reserve + BG_GetAmmoInClip(ps, weapon);
}

// 00971AC0  bg_weapons_ammo.cpp:763 (140652E20)
void PM_ReloadClip(playerState_s *ps)
{
	const Weapon weapon = ps->bRunLeftGun ? BG_GetDualWieldWeapon(ps->weapon) : ps->weapon;
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	const int state = ps->bRunLeftGun ? ps->weaponstateLeft : ps->weaponstate;
	const bool startingOrEnding = state >= WEAPON_RELOAD_START && state <= WEAPON_RELOAD_END;
	const int startAdd = BG_GetReloadStartAdd(weapon);
	if (startingOrEnding && !startAdd)
		return;

	const int reserve = BG_GetAmmoNotInClip(ps, weapon);
	const int slot = AmmoSlot(ps, BG_GetWeaponForAmmoClip(weapon));
	// B0521: as in PM_WeaponUseAmmo, writing the clip assumes the weapon is held.
	AmmoClip *clip = slot >= 0 ? &ps->ammoInClip[slot] : nullptr;
	if (def->fuelTankWeapon)
		clip->count = 0;
	const int size = BG_GetClipSize(weapon);
	int amount = size - (clip ? clip->count : 0);
	if (amount > reserve)
		amount = reserve;
	if (startingOrEnding)
	{
		if (startAdd < size && startAdd < amount)
			amount = startAdd;
	}
	else
	{
		const int add = BG_GetReloadAmmoAdd(weapon);
		if (add && add < size && add < amount && !BG_WeaponUsedOnVehicle(ps->eFlags))
			amount = add;
	}

	// B0526: even negative amounts transfer rounds if a clip is above its current capacity.
	if (!amount)
		return;
	const int pool = AmmoSlot(ps, BG_GetWeaponForAmmoPool(weapon));
	if (pool >= 0)
	{
		int &count = ps->ammoNotInClip[pool].count;
		count -= amount;
		if (count < 0)
			count = 0;
	}
	clip->count += amount;
	if (clip->count < 0)
		clip->count = 0;
	ps->eFlags2 &= ~0x400;
	if (def->fuelTankWeapon && ps->weapon.weaponIdx)
	{
		int held = AmmoSlot(ps, ps->weapon);
		if (held >= 0)
			ps->heldWeapons[held].fuelTankTime = 0;
	}
	const int event = ps->predictableEventSequence & 3;
	ps->predictableEvents[event] = EV_RELOAD_ADDAMMO;
	ps->predictableEventParms[event] = 0;
	ps->predictableEventSequence = (ps->predictableEventSequence + 1) & 0xFF;
}

// 00971C10  bg_weapons_ammo.cpp:887 (1406531D0)
int PM_WeaponUseAmmo(playerState_s *ps, Weapon weapon, int amount)
{
	// B0521: no player_sustainAmmo check in the Store. BG_AddAmmoToClip assumes a held clip.
	const int slot = AmmoSlot(ps, BG_GetWeaponForAmmoClip(weapon));
	AmmoClip *clip = slot >= 0 ? &ps->ammoInClip[slot] : nullptr;
	const int available = clip ? clip->count : 0;
	const int remaining = available - (amount <= available ? amount : available);
	clip->count = remaining > 0 ? remaining : 0;
	return clip->count;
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

#endif
