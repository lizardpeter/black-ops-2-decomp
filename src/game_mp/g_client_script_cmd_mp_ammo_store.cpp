// game_mp/g_client_script_cmd_mp.cpp: inventory and ammunition.
#ifdef T6_STORE
#include "game_mp/g_client_script_cmd_mp_store.h"
#include "game/g_script_args_store.h"
#include "bgame/bg_weapons_store.h"

void Scr_VerifyWeaponIndex(Weapon weapon, const char *name);
void Player_SwitchToWeapon(gentity_t *entity, bool immediate);
int Add_Ammo(gentity_t *ent, Weapon weapon, int count, int fillClip);
static_assert(__builtin_offsetof(PlayerHeldWeapon, heatPercent) == 8, "PlayerHeldWeapon.heatPercent");
static_assert(__builtin_offsetof(WeaponDef, bClipOnly) == 0x815, "WeaponDef.bClipOnly");
static_assert(__builtin_offsetof(WeaponDef, ammoCountClipRelative) == 0x591, "WeaponDef.ammoCountClipRelative");

// name made up: mutable slot of a held weapon, matching the full weapon including attachments.
static PlayerHeldWeapon *FindHeldWeaponForUpdate(playerState_s *ps, Weapon weapon)
{
	return const_cast<PlayerHeldWeapon *>(BG_GetHeldWeaponConst(ps, weapon));
}

// 005C47C0  g_client_script_cmd_mp.cpp:1412 (14026FF40)
void PlayerCmd_hasWeapon(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	playerState_s *ps = &entity->client->ps;
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	Scr_AddBool(SCRIPTINSTANCE_SERVER, BG_GetHeldWeaponConst(ps, weapon) != nullptr);
}

// 005C4F90  g_client_script_cmd_mp.cpp:1593 (140270BD0)
void PlayerCmd_giveMaxAmmo(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	playerState_s *ps = &entity->client->ps;
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	if (!BG_GetHeldWeaponConst(ps, weapon))
		return;
	int limit = BG_GetAmmoPlayerMax(ps, weapon, Weapon{});
	int current = BG_GetAmmoNotInClip(ps, weapon);
	int count = static_cast<int>(static_cast<unsigned>(limit) - current);
	if (count > 0)
		Add_Ammo(entity, weapon, count, 0);
}

// 005C50A0  g_client_script_cmd_mp.cpp:1618 (140270D90)
void PlayerCmd_getFractionStartAmmo(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	playerState_s *ps = &entity->client->ps;
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	float fraction = 1.0f;
	if (BG_GetHeldWeaponConst(ps, weapon))
	{
		const WeaponDef *def = BG_GetWeaponDef(weapon);
		int start = def->iStartAmmo;
		if (def->ammoCountClipRelative)
			start = static_cast<int>(static_cast<unsigned>(start) * BG_GetClipSize(weapon));
		if (start > 0)
		{
			int current = BG_GetAmmoNotInClip(ps, weapon);
			fraction = current > 0 ? static_cast<float>(current) / start : 0.0f;
		}
	}
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, fraction);
}

// 005C53E0  g_client_script_cmd_mp.cpp:1706 (140271410)
void PlayerCmd_SetWeaponHeatPercent(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	playerState_s *ps = &entity->client->ps;
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	if (!BG_GetHeldWeaponConst(ps, weapon))
		return;
	float heat = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	if (PlayerHeldWeapon *held = FindHeldWeaponForUpdate(&entity->client->ps, weapon))
		held->heatPercent = heat;
}

// 005C6580  g_client_script_cmd_mp.cpp:2563 (140274270)
void PlayerCmd_initialWeaponRaise(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	playerState_s *ps = &entity->client->ps;
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	if (weapon.weaponIdx >= bg_lastParsedWeaponIndex + 1)
		return;
	PlayerHeldWeapon *held = FindHeldWeaponForUpdate(ps, weapon);
	if (!held)
		return;
	held->heldBefore = false;
	Player_SwitchToWeapon(entity, true);
	entity->client->ps.pm_flags &= ~0x400;
}

// 005CA820  g_client_script_cmd_mp.cpp:5066 (14027B400)
void PlayerCmd_SetWeaponAmmoStock(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	int count = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	Weapon weapon = G_GetWeaponForName(name);
	playerState_s *ps = &entity->client->ps;
	if (isWeaponNone(weapon))
		return;
	if (BG_GetWeaponDef(weapon)->bClipOnly)
	{
		int limit = BG_GetClipSize(weapon);
		if (count > limit)
			count = limit;
		Weapon clip = BG_GetWeaponForAmmoClip(weapon);
		AmmoClip *ammo = nullptr;
		for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
		{
			if (ps->heldWeapons[i].weapon.weaponData == clip.weaponData)
			{
				ammo = &ps->ammoInClip[i];
				break;
			}
		}
		// B1025: the clip path assumes the weapon is held. A missing clip leaves ammo null.
		ammo->count = count > 0 ? count : 0;
	}
	else
	{
		int limit = BG_GetAmmoPlayerMax(ps, weapon, Weapon{});
		if (count > limit)
			count = limit;
		Weapon pool = BG_GetWeaponForAmmoPool(weapon);
		for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
		{
			if (ps->heldWeapons[i].weapon.weaponData == pool.weaponData)
			{
				ps->ammoNotInClip[i].count = count > 0 ? count : 0;
				break;
			}
		}
	}
}

// 005CA9E0  g_client_script_cmd_mp.cpp:5107 (14027B920)
void PlayerCmd_GetWeaponAmmoClip(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	playerState_s *ps = &entity->client->ps;
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	int ammo = isWeaponNone(weapon) ? 0 : BG_GetAmmoInClip(ps, weapon);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, ammo);
}

// 005CAAB0  g_client_script_cmd_mp.cpp:5126 (14027BA90)
void PlayerCmd_GetWeaponAmmoStock(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	playerState_s *ps = &entity->client->ps;
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	int ammo = 0;
	if (!isWeaponNone(weapon))
		ammo = BG_GetWeaponDef(weapon)->bClipOnly ? BG_GetAmmoInClip(ps, weapon) : BG_GetAmmoNotInClip(ps, weapon);
	Scr_AddInt(SCRIPTINSTANCE_SERVER, ammo);
}

// 005CABB0  g_client_script_cmd_mp.cpp:5152 (14027BE00)
void PlayerCmd_AnyAmmoForWeaponModes(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = G_GetWeaponForName(name);
	Scr_VerifyWeaponIndex(weapon, name);
	const playerState_s *ps = &entity->client->ps;
	unsigned ammo = BG_WeaponAmmo(ps, weapon);
	Weapon alt = BG_GetAltWeapon(weapon);
	if (!isWeaponNone(alt))
		ammo += BG_WeaponAmmo(ps, alt);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ammo != 0);
}
#endif
