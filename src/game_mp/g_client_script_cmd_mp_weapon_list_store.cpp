// game_mp/g_client_script_cmd_mp.cpp: player weapon names and inventory lists.
#ifdef T6_STORE
#include "game_mp/g_client_script_cmd_mp_store.h"
#include "game/g_script_args_store.h"
#include "bgame/bg_weapons_store.h"

static_assert(__builtin_offsetof(gclient_t, sessionState) == 0x5410, "gclient_t.sess.sessionState");

static void AddWeaponName(Weapon weapon)
{
	char name[1024];
	Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetWeaponName(weapon, name, sizeof(name)));
}

static void AddCurrentWeapon(const gclient_t *client, Weapon weapon)
{
	if (client->sessionState == 0 && weapon.weaponIdx && weapon.weaponIdx != 255)
		AddWeaponName(weapon);
	else
		Scr_AddString(SCRIPTINSTANCE_SERVER, "none");
}

static void AddHeldWeapons(const gentity_t *entity, bool primaryOnly, bool includeAltMode)
{
	Scr_MakeArray(SCRIPTINSTANCE_SERVER);
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
	{
		Weapon weapon = entity->client->ps.heldWeapons[i].weapon;
		if (isWeaponNone(weapon))
			continue;
		const WeaponDef *def = BG_GetWeaponDef(weapon);
		if (primaryOnly)
		{
			if (def->inventoryType != WEAPINVENTORY_PRIMARY)
				continue;
#ifndef T6_STORE_ZM
			// B1013: Zombies includes carried killstreak weapons among the primaries.
			if (def->bIsCarriedKillstreakWeapon)
				continue;
#endif
		}
		else if ((!includeAltMode && def->inventoryType == WEAPINVENTORY_ALTMODE) ||
		         def->inventoryType == WEAPINVENTORY_DWLEFTHAND)
			continue;
		if (BG_IsDualWield(weapon) && def->playerAnimType == 1)
			continue;
		AddWeaponName(weapon);
		Scr_AddArray(SCRIPTINSTANCE_SERVER);
	}
}

// 005C3A60  g_client_script_cmd_mp.cpp:996 (14026EC40)
void PlayerCmd_getCurrentWeapon(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	AddCurrentWeapon(client, client->ps.weapon);
}

// 005C3B70  g_client_script_cmd_mp.cpp:1032 (14026ED90)
void PlayerCmd_getCurrentWeaponAltWeapon(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	Weapon weapon = client->ps.weapon;
	if (isWeaponNone(weapon) || weapon.weaponIdx == 255)
		weapon = client->cmd.weapon;
	if (!isWeaponNone(weapon) && weapon.weaponIdx != 255)
	{
		Weapon alt = BG_GetAltWeapon(weapon);
		if (!isWeaponNone(alt))
		{
			AddWeaponName(alt);
			return;
		}
	}
	Scr_AddString(SCRIPTINSTANCE_SERVER, "none");
}

// 005C3E00  g_client_script_cmd_mp.cpp:1097 (14026F0D0)
void PlayerCmd_getCurrentWeaponSpinLerp(scr_entref_t entref)
{
	playerState_s &ps = GetCommandPlayer(entref)->client->ps;
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, ps.weapon.weaponIdx ? ps.weaponSpinLerp : 0.0f);
}

// 005C43C0  g_client_script_cmd_mp.cpp:1295 (14026FA40)
void PlayerCmd_getCurrentOffhand(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	AddCurrentWeapon(client, client->ps.offHandWeapon);
}

// 005CEF20  g_client_script_cmd_mp.cpp:6825 (1402817C0)
void PlayerCmd_GetInventoryWeapon(scr_entref_t entref)
{
	AddWeaponName(GetCommandPlayer(entref)->client->ps.inventoryWeapon);
}

// 005CF0E0  g_client_script_cmd_mp.cpp:6870 (140281A30)
void PlayerCmd_GetWeaponsList(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	bool includeAltMode = Scr_GetNumParam(SCRIPTINSTANCE_SERVER) && Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	AddHeldWeapons(entity, false, includeAltMode);
}

// 005CF230  g_client_script_cmd_mp.cpp:6911 (140281BA0)
void PlayerCmd_GetWeaponsListPrimaries(scr_entref_t entref)
{
	AddHeldWeapons(GetCommandPlayer(entref), true, false);
}
#endif
