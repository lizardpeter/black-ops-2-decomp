// game_mp/g_scr_main_mp.cpp: weapon categories, attachments, related weapons and filtered lists.
#ifdef T6_STORE
#include "game_mp/g_scr_weapon_store.h"
#include "bgame/bg_weapons_attachment_store.h"

static void AddWeaponNameOrNone(Weapon weapon)
{
	if (isWeaponNone(weapon))
		Scr_AddConstString(SCRIPTINSTANCE_SERVER, scr_const.none);
	else
	{
		char buffer[1024];
		Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetWeaponName(weapon, buffer, sizeof(buffer)));
	}
}

// 0061C2F0  g_scr_main_mp.cpp:6590 (1402DA560)
void GScr_WeaponType()
{
	Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetWeaponTypeName(BG_GetWeaponDef(VerifiedWeapon())->weapType));
}

// 0061C330  g_scr_main_mp.cpp:6605 (1402DA5E0)
void GScr_WeaponClass()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	if (isWeaponNone(weapon))
		Scr_AddString(SCRIPTINSTANCE_SERVER, "none");
	else
		Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetWeaponClassName(BG_GetWeaponDef(weapon)->weapClass));
}

// 0061C3B0  g_scr_main_mp.cpp:6640 (1402DA840)
void GScr_WeaponInventoryType()
{
	const WeaponDef *def = BG_GetWeaponDef(VerifiedWeapon());
	Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetWeaponInventoryTypeName(def->inventoryType));
}

// 0061C4D0  g_scr_main_mp.cpp:6680 (1402DAA60)
void GScr_GetWeaponSupportedAttachments()
{
	Weapon weapon = VerifiedWeapon();
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	if (isWeaponNone(weapon))
		return;
	const WeaponVariantDef *variant = BG_GetWeaponVariantDef(weapon);
	for (int i = 0; i < ATTACHMENT_TYPE_COUNT; ++i)
	{
		if (variant->attachments[i])
		{
			Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetAttachmentName(i));
			Scr_AddArray(SCRIPTINSTANCE_SERVER);
		}
	}
}

// 0061C880  g_scr_main_mp.cpp:6863 (1402DB0F0)
void GScr_WeaponAltWeaponName()
{
	AddWeaponNameOrNone(BG_GetAltWeapon(VerifiedWeapon()));
}

// 0061C910  g_scr_main_mp.cpp:6895 (1402DB1A0)
void GScr_WeaponDualWieldWeaponName()
{
	Weapon weapon = VerifiedWeapon();
	if (BG_IsDualWield(weapon))
		AddWeaponNameOrNone(BG_GetDualWieldWeapon(weapon));
	else
		Scr_AddConstString(SCRIPTINSTANCE_SERVER, scr_const.none);
}

// 0061CA10  g_scr_main_mp.cpp:6945 (1402DB300)
void GScr_GetWatcherWeapons()
{
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	// B1014: the last parsed index itself is omitted.
	for (unsigned i = 0; i < bg_lastParsedWeaponIndex; ++i)
	{
		Weapon weapon = {};
		weapon.weaponIdx = i;
		if (BG_GetWeaponDef(weapon)->bDieOnRespawn)
		{
			char name[1024];
			Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetWeaponName(weapon, name, sizeof(name)));
			Scr_AddArray(SCRIPTINSTANCE_SERVER);
		}
	}
}

// 0061CAA0  g_scr_main_mp.cpp:6966 (1402DB390)
void GScr_GetRetrievableWeapons()
{
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	// B1014: the last parsed index itself is omitted.
	for (unsigned i = 0; i < bg_lastParsedWeaponIndex; ++i)
	{
		Weapon weapon = {};
		weapon.weaponIdx = i;
		if (BG_GetWeaponDef(weapon)->bRetrievable)
		{
			char name[1024];
			Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetWeaponName(weapon, name, sizeof(name)));
			Scr_AddArray(SCRIPTINSTANCE_SERVER);
		}
	}
}
#endif
