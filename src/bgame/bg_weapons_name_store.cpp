// bgame/bg_weapons.cpp: format the full weapon name for scripts and diagnostics.
#ifdef T6_STORE
#include "bgame/bg_weapons_store.h"
#include "bgame/bg_weapons_attachment_store.h"

// 00967B20  BG_GetWeaponName, bgame/bg_weapons.cpp:8417 (140651AB0)
char *BG_GetWeaponName(Weapon weapon, char *name, unsigned /*size*/)
{
	// B1012: the Store specializes the server's size argument to a 1024-byte buffer.
	constexpr unsigned limit = 1023;
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(weapon);
	unsigned length = 0;
	const char *base = variant->szInternalName;
	while (length < limit && *base)
		name[length++] = *base++;

	if (variant->attachments[0])
	{
		unsigned indices[] = {weapon.attachment1, weapon.attachment2, weapon.attachment3};
		const char *names[MAX_WEAPON_ATTACHMENTS] = {};
		for (int i = 0; i < MAX_WEAPON_ATTACHMENTS; ++i)
		{
			if (indices[i])
				names[i] = BG_GetAttachmentName(variant->attachments[indices[i]]->attachmentType);
		}
		for (const char *attachment : names)
		{
			if (!attachment || length >= limit)
				continue;
			name[length++] = '+';
			while (length < limit && *attachment)
				name[length++] = *attachment++;
		}
	}
	name[length] = '\0';
	return name;
}
#endif
