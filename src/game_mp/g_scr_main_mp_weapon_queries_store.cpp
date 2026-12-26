// game_mp/g_scr_main_mp.cpp, Store build: script queries about the weapon named by argument zero.
// Some commands accept a missing weapon, some verify the index and others raise their own argument error.
#ifdef T6_STORE
#include "game_mp/g_scr_weapon_store.h"

static Weapon DamageQueryWeapon()
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = G_GetWeaponForName(name);
	if (isWeaponNone(weapon))
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, *name ? va("Invalid weapon name %s", name) : "Invalid weapon name");
	return weapon;
}

static const WeaponDef *SoundWeaponDef()
{
	Weapon weapon;
	weapon.weaponData = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (!weapon.weaponIdx || weapon.weaponIdx == 255)
		return nullptr;
	return BG_GetWeaponDef(weapon);
}

// 0061C1F0  g_scr_main_mp.cpp:6520 (1402DA1D0)
void GScr_WeaponClipSize()
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, BG_GetClipSize(VerifiedWeapon()));
}

// 0061C220  g_scr_main_mp.cpp:6533 (1402DA330)
void GScr_WeaponIsSemiAuto()
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, BG_GetFireType(VerifiedWeapon()) == WEAPON_FIRETYPE_SINGLESHOT);
}

// 0061C260  g_scr_main_mp.cpp:6546 (1402DA3F0)
void GScr_WeaponIsBoltAction()
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, BG_GetWeaponDef(VerifiedWeapon())->bBoltAction);
}

// 0061C2A0  g_scr_main_mp.cpp:6571 (1402DA4B0)
void GScr_WeaponIsGasWeapon()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	Scr_AddBool(SCRIPTINSTANCE_SERVER, !isWeaponNone(weapon) && BG_GetWeaponDef(weapon)->weapType == WEAPTYPE_GAS);
}

// 0061C3F0  g_scr_main_mp.cpp:6655 (1402DA8C0)
void GScr_WeaponStartAmmo()
{
	Weapon weapon = VerifiedWeapon();
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	int ammo = def->iStartAmmo;
	if (def->ammoCountClipRelative)
		ammo = static_cast<int>(static_cast<unsigned>(ammo) * BG_GetClipSize(weapon));
	Scr_AddInt(SCRIPTINSTANCE_SERVER, ammo);
}

// 0061C460  g_scr_main_mp.cpp:6668 (1402DA990)
void GScr_WeaponMaxAmmo()
{
	Weapon weapon = VerifiedWeapon();
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	int ammo = def->iMaxAmmo;
	if (def->ammoCountClipRelative)
		ammo = static_cast<int>(static_cast<unsigned>(ammo) * BG_GetClipSize(weapon));
	Scr_AddInt(SCRIPTINSTANCE_SERVER, ammo);
}

// 0061C720  g_scr_main_mp.cpp:6786 (1402DAE10)
void GScr_WeaponAttachmentCount()
{
	Weapon weapon = VerifiedWeapon();
	int count = 0;
	if (weapon.attachment1)
	{
		count = 1;
		if (weapon.attachment2)
			count = weapon.attachment3 ? 3 : 2;
	}
	Scr_AddInt(SCRIPTINSTANCE_SERVER, count);
}

// 0061C9D0  g_scr_main_mp.cpp:6933 (1402DB250)
void GScr_WeaponIsDualWield()
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, BG_IsDualWield(VerifiedWeapon()));
}

// 0061CB30  g_scr_main_mp.cpp:6997 (1402DB420)
void GScr_GetWeaponIndexFromName()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	Scr_AddInt(SCRIPTINSTANCE_SERVER, weapon.weaponIdx);
}

// 0061CB50  g_scr_main_mp.cpp:7018 (1402DB4B0)
void GScr_GetWeaponFireSound()
{
	const WeaponDef *def = SoundWeaponDef();
	Scr_AddString(SCRIPTINSTANCE_SERVER, def ? def->fireSound : "");
}

// 0061CBA0  g_scr_main_mp.cpp:7044 (1402DB500)
void GScr_GetWeaponFireSoundPlayer()
{
	const WeaponDef *def = SoundWeaponDef();
	Scr_AddString(SCRIPTINSTANCE_SERVER, def ? def->fireSoundPlayer : "");
}

// 0061CBF0  g_scr_main_mp.cpp:7070 (1402DB550)
void GScr_GetWeaponPickupSound()
{
	const WeaponDef *def = SoundWeaponDef();
	Scr_AddString(SCRIPTINSTANCE_SERVER, def ? def->pickupSound : "");
}

// 0061CC40  g_scr_main_mp.cpp:7096 (1402DB5A0)
void GScr_GetWeaponPickupSoundPlayer()
{
	const WeaponDef *def = SoundWeaponDef();
	Scr_AddString(SCRIPTINSTANCE_SERVER, def ? def->pickupSoundPlayer : "");
}

// 0061CDD0  g_scr_main_mp.cpp:7206 (1402DB7F0)
void GScr_WeaponFireTime()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, isWeaponNone(weapon) ? 0.0f : BG_GetFireTime(weapon) * 0.001f);
}

// 0061CE30  g_scr_main_mp.cpp:7224 (1402DB8E0)
void GScr_WeaponReloadTime()
{
	Weapon weapon = VerifiedWeapon();
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, isWeaponNone(weapon) ? 0.0f : BG_GetReloadAddTime(weapon) * 0.001f);
}

// 0061CEA0  g_scr_main_mp.cpp:7246 (1402DB9F0)
void GScr_WeaponBlocksProne()
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, BG_GetWeaponDef(VerifiedWeapon())->blocksProne);
}

// 0061CF10  g_scr_main_mp.cpp:7285 (1402DBBC0)
void GScr_IsWeaponClipOnly()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	Scr_AddBool(SCRIPTINSTANCE_SERVER, !isWeaponNone(weapon) && BG_GetWeaponDef(weapon)->bClipOnly);
}

// 0061CF50  g_scr_main_mp.cpp:7300 (1402DBCB0)
void GScr_IsWeaponDetonationTimed()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	Scr_AddBool(SCRIPTINSTANCE_SERVER, !isWeaponNone(weapon) && BG_GetWeaponDef(weapon)->timedDetonation);
}

// 0062A3F0  g_scr_main_mp.cpp:16595 (1402F0310)
void GScr_GetWeaponMinDamageRange()
{
	Weapon weapon = DamageQueryWeapon();
	float scale = BG_GetDamageRangeScale(weapon);
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, scale * BG_GetWeaponDef(weapon)->damageRange[5]);
}

// 0062A480  g_scr_main_mp.cpp:16629 (1402F0420)
void GScr_GetWeaponMaxDamageRange()
{
	Weapon weapon = DamageQueryWeapon();
	float scale = BG_GetDamageRangeScale(weapon);
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, scale * BG_GetWeaponDef(weapon)->damageRange[0]);
}

// 0062A510  g_scr_main_mp.cpp:16663 (1402F0530)
void GScr_GetWeaponMinDamage()
{
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, static_cast<float>(BG_GetWeaponDef(DamageQueryWeapon())->damage[5]));
}

// 0062A590  g_scr_main_mp.cpp:16696 (1402F0630)
void GScr_GetWeaponMaxDamage()
{
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, static_cast<float>(BG_GetWeaponDef(DamageQueryWeapon())->damage[0]));
}

// 0062A610  g_scr_main_mp.cpp:16729 (1402F0730)
void GScr_GetWeaponFuseTime()
{
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, static_cast<float>(BG_GetWeaponDef(DamageQueryWeapon())->fuseTime));
}

// 0062A690  g_scr_main_mp.cpp:16761 (1402F0830)
void GScr_GetWeaponExplosionRadius()
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, BG_GetWeaponDef(DamageQueryWeapon())->iExplosionRadius);
}

// 0062A780  g_scr_main_mp.cpp:16838 (1402F0920)
void GScr_IsWeaponDisallowedAtMatchStart()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	Scr_AddBool(SCRIPTINSTANCE_SERVER, !isWeaponNone(weapon) && BG_GetWeaponDef(weapon)->bDisallowAtMatchStart);
}

// 0062A7F0  g_scr_main_mp.cpp:16868 (1402F0A10)
void GScr_IsWeaponSpecificUse()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	Scr_AddBool(SCRIPTINSTANCE_SERVER, !isWeaponNone(weapon) && BG_GetWeaponDef(weapon)->offhandSlot == 4);
}

// 0062A860  g_scr_main_mp.cpp:16897 (1402F0B00)
void GScr_IsWeaponEquipment()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	Scr_AddBool(SCRIPTINSTANCE_SERVER, !isWeaponNone(weapon) && BG_GetWeaponDef(weapon)->offhandSlot == 3);
}

// 0062A8D0  g_scr_main_mp.cpp:16926 (1402F0BF0)
void GScr_IsWeaponPrimary()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	// B1004: leave the result undefined for an unknown weapon.
	if (!isWeaponNone(weapon))
		Scr_AddBool(SCRIPTINSTANCE_SERVER, BG_GetWeaponDef(weapon)->inventoryType == WEAPINVENTORY_PRIMARY);
}

// 0062A930  g_scr_main_mp.cpp:16955 (1402F0CE0)
void GScr_IsWeaponScopeOverlay()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	// B1004: leave the result undefined for an unknown weapon.
	if (!isWeaponNone(weapon))
		Scr_AddBool(SCRIPTINSTANCE_SERVER, BG_GetOverlayReticle(weapon) != 0);
}
#endif
