// bgame/bg_perks.cpp (Store builds)
#define T6_SOURCE "bgame/bg_perks.cpp"
#ifdef T6_STORE

#include <ctype.h>

#include "bgame/bg_weapons_store.h"
#include "t6_static.h"

T6_STATIC const char *bg_perkNames[PERK_COUNT] T6_AT("", "bg_perkNames");
extern int bg_perkNameHashes[PERK_COUNT];

// 00925B80  bgame/bg_animation.cpp (inlined): -1 is kept for the end of a table
static inline int BG_StringHashValue(const char *fname)
{
	int hash = 0;
	for (int i = 119; *fname; ++fname, ++i)
		hash += (char)tolower(*fname) * i;
	return hash == -1 ? 0 : hash;
}

// 009409F0  bgame/bg_perks.cpp:111 (1406230C0): PERK_COUNT for a name that isn't a perk's
unsigned int BG_GetPerkIndexForName(const char *perkName)
{
	if (!perkName)
		return PERK_COUNT;
	const int hash = BG_StringHashValue(perkName);
	for (unsigned int i = 0; i < PERK_COUNT; ++i)
	{
		if (hash == bg_perkNameHashes[i])
			return i;
	}
	return PERK_COUNT;
}

// 00940A40  bgame/bg_perks.cpp:138 (inlined in PlayerCmd_GetPerks at 140282479)
const char *BG_GetPerkNameForIndex(unsigned int perkIndex)
{
	return bg_perkNames[perkIndex];
}

// 009414C0  bgame/bg_perks.cpp:221 (140624010): the weapon's own, or an attachment's
bool BG_WeaponHasPerk(Weapon weapon, unsigned int perkIndex)
{
	const unsigned int bit = 1u << (perkIndex & 31);
	if (BG_GetWeaponVariantDef(weapon)->perks[(int)perkIndex >> 5] & bit)
		return true;
	WeaponAttachment *attachments[MAX_WEAPON_ATTACHMENTS];
	BG_GetWeaponAttachments(weapon, attachments);
	for (int i = 0; i < MAX_WEAPON_ATTACHMENTS && attachments[i]; ++i)
	{
		if (attachments[i]->perks[(int)perkIndex >> 5] & bit)
			return true;
	}
	return false;
}
#endif
