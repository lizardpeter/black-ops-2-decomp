// Supply the same weapon variants and the original attachment strings to both implementations.
#include "bgame/bg_weapons_store.h"
#include "bgame/bg_weapons_attachment_store.h"
#include <cstring>
#define MS __attribute__((ms_abi))

WeaponVariantDef *bg_weaponVariantDefs[256];
const char *s_attachmentNames[ATTACHMENT_TYPE_COUNT];
static WeaponVariantDef variant;
static WeaponAttachment attachments[64];
static WeaponAttachment *slots[64];
static char internal[1200];

using Name = char *(MS *)(Weapon, char *, unsigned);
extern "C" int CheckName(Name original, WeaponVariantDef **variants, const char **names)
{
	memcpy(s_attachmentNames, names, sizeof(s_attachmentNames));
	for (int i = 0; i < 64; ++i)
	{
		attachments[i].attachmentType = static_cast<eAttachment>(i % (ATTACHMENT_TYPE_COUNT + 1));
		slots[i] = &attachments[i];
	}
	variant.attachments = slots;
	variant.szInternalName = internal;
	for (int i = 0; i < 256; ++i)
		variants[i] = bg_weaponVariantDefs[i] = &variant;

	const unsigned lengths[] = {0, 1, 12, 980, 1009, 1021, 1022, 1023, 1024, 1101};
	unsigned random = 174345;
	for (unsigned i = 0; i < 4096; ++i)
	{
		Weapon weapon;
		random = random * 1664525u + 1013904223u;
		weapon.weaponData = i < 256 ? i : random;
		slots[0] = i % 11 == 0 ? nullptr : &attachments[0];
		memset(internal, 'a' + i % 26, sizeof(internal));
		internal[lengths[i % 10]] = 0;
		char expected[1040], actual[1040];
		memset(expected, 0x57, sizeof(expected));
		memset(actual, 0x57, sizeof(actual));
		unsigned size = i % 3 ? 1024 : 8;
		if (original(weapon, expected, size) != expected || BG_GetWeaponName(weapon, actual, size) != actual ||
		    memcmp(expected, actual, sizeof(actual)))
			return i + 1;
	}
	return 0;
}
