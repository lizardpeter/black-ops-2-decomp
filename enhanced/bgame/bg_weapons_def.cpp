// bgame/bg_weapons_def.cpp, enhanced (P0153; Store ZM): an attachment whose other weapon is missing has none.
//
// Some attachments make a second weapon out of a weapon: a grenade launcher, a masterkey, one sight of two. Its name is
// in the attachment, and the original ends the game when a map does not have it (B0208). The unreleased Zombies maps
// were never finished in this: each lacks one to four that its upgraded weapons name (dualoptic_saritch_upgraded_zm in
// zm_prototype), and none could start. Here such an attachment is only what it is without its second weapon.
#if defined(T6_STORE) && defined(T6_STORE_ZM)
#include "bgame/bg_public.h"
#include "qcommon/qcommon.h"

#include <stddef.h>

typedef void (*RegisterWeapon)(unsigned int);
Weapon BG_GetWeaponForName(const char *name, RegisterWeapon regWeap);
char *BG_GetWeaponName(Weapon weapon, char *output, unsigned int maxStringLen);
int BG_UnlockablesGetItemIndexFromName(const char *itemName);

namespace
{
// what bg_public.h has no names for (Store ZM 140651BF0)
template <typename T> T &At(void *p, size_t offset) { return *reinterpret_cast<T *>(static_cast<char *>(p) + offset); }
constexpr size_t weaponInventoryType = 0x44, weaponItemIndex = 0x54, weaponParentName = 0x58;
constexpr size_t variantCount = 0x8, variantAltName = 0x20;
constexpr size_t attachmentType = 0x8, attachmentAltName = 0x18;
constexpr int inventoryAltMode = 3, attachmentCount = 95, attachmentDualOptic = 0xB;
}  // namespace

// Store ZM 140651BF0; the server's BG_SetupAttachmentAlts (009731F0) is inline in it
void BG_SetupWeaponAlts(Weapon weapon, RegisterWeapon regWeap)
{
	WeaponVariantDef *variant = bg_weaponVariantDefs[weapon.weaponIdx];
	variant->altWeaponIndex = 0;
	if (At<int>(variant->weapDef, weaponInventoryType) != inventoryAltMode)
	{
		for (int i = 0; i < attachmentCount; ++i)
		{
			WeaponAttachmentUnique *unique = variant->attachmentUniques[i];
			if (!unique)
				continue;
			unique->altWeaponIndex = 0;
			const char *altName = At<const char *>(unique, attachmentAltName);
			if (!*altName)
				continue;
			const Weapon alt = BG_GetWeaponForName(altName, regWeap);
			if (!alt.weaponIdx)
				continue;  // the original: Com_Error(ERR_DROP, ...)
			WeaponVariantDef *altVariant = bg_weaponVariantDefs[alt.weaponIdx];
			At<int>(altVariant, variantCount) = -(int)weapon.weaponIdx;
			altVariant->attachments = variant->attachments;
			altVariant->attachmentUniques = variant->attachmentUniques;
			altVariant->altWeaponIndex = weapon.weaponIdx;
			unique->altWeaponIndex = alt.weaponIdx;
			if (At<int>(unique, attachmentType) != attachmentDualOptic || !altVariant->weapDef)
				continue;
			if (const char *parent = At<const char *>(altVariant->weapDef, weaponParentName))
			{
				const int item = BG_UnlockablesGetItemIndexFromName(parent);
				At<int>(altVariant->weapDef, weaponItemIndex) = item;
			}
		}
	}
	const char *altName = At<const char *>(variant, variantAltName);
	if (!*altName)
		return;
	const Weapon alt = BG_GetWeaponForName(altName, regWeap);
	if (!alt.weaponIdx)
	{
		char name[1024];
		Com_Error(ERR_DROP, "\x15" "could not find altWeapon '%s' for weapon '%s'", altName,
		          BG_GetWeaponName(weapon, name, sizeof(name)));
	}
	variant->altWeaponIndex = alt.weaponIdx;
}
#endif
