// game_mp/g_client_script_cmd_mp.cpp: held weapons, weapon switching and removal.
#ifdef T6_STORE
#include "game_mp/g_client_script_cmd_mp_store.h"
#include "game/g_script_args_store.h"
#include "bgame/bg_weapons_store.h"

void Scr_VerifyWeaponIndex(Weapon weapon, const char *weaponName);
void G_SelectWeapon(ClientNum_t clientNum, Weapon weapon);
int BG_TakePlayerWeapon(playerState_s *ps, Weapon weapon);
static_assert(__builtin_offsetof(PlayerHeldWeapon, heldBefore) == 0x16, "PlayerHeldWeapon.heldBefore");
static_assert(__builtin_offsetof(usercmd_s, weapon) == 0x18, "usercmd_s.weapon");
static_assert(__builtin_offsetof(client_t, bIsTestClient) == 0x4048C, "client_t.bIsTestClient");

// 005C0D10  bgame/bg_weapons.h:472 (14026C100)
void BG_SetEverHadAllPlayerHeldWeapons(playerState_s *ps, bool heldBefore)
{
	for (PlayerHeldWeapon &held : ps->heldWeapons)
	{
		if (!isWeaponNone(held.weapon))
			held.heldBefore = heldBefore;
	}
}

// 005C48C0  g_client_script_cmd_mp.cpp:1428 (1402700E0)
void Player_SwitchToWeapon(gentity_t *entity, bool immediate)
{
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	Weapon weapon = G_GetWeaponForName(name);
	Scr_VerifyWeaponIndex(weapon, name);
	int number = entity->s.number;
	bool isBot = svs.clients[number].bIsTestClient == 1;
	playerState_s &ps = entity->client->ps;
	if (!BG_GetHeldWeaponConst(&ps, weapon))
	{
		Scr_AddBool(SCRIPTINSTANCE_SERVER, false);
		return;
	}
	if (isBot)
		level.bots[number].weapon = weapon.weaponData;
	else
	{
		if (immediate)
			ps.weapon.weaponData = 0;
		G_SelectWeapon(static_cast<ClientNum_t>(ps.clientNum), weapon);
	}
	Scr_AddBool(SCRIPTINSTANCE_SERVER, true);
}

// 005C36F0  g_client_script_cmd_mp.cpp:899 (14026E9A0)
void PlayerCmd_takeWeapon(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	gclient_t *client = entity->client;
	if (weapon.weaponData == client->ps.weapon.weaponData)
	{
		client->ps.weapon.weaponData = 0;
		client->cmd.weapon.weaponData = 0;
	}
	BG_TakePlayerWeapon(&client->ps, weapon);
}

// 005C37C0  g_client_script_cmd_mp.cpp:920 (14026EAA0)
void PlayerCmd_takeAllWeapons(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	entity->client->ps.weapon.weaponData = 0;
	entity->client->cmd.weapon.weaponData = 0;
	for (int i = 0; i < NUM_HELD_WEAPONS; ++i)
	{
		playerState_s &ps = entity->client->ps;
		Weapon weapon = ps.heldWeapons[i].weapon;
		if (!isWeaponNone(weapon))
			BG_TakePlayerWeapon(&ps, weapon);
	}
}

// 005C4A00  g_client_script_cmd_mp.cpp:1473 (1402702E0)
void PlayerCmd_switchToWeapon(scr_entref_t entref)
{
	Player_SwitchToWeapon(GetCommandPlayer(entref), false);
}

// 005C4AA0  g_client_script_cmd_mp.cpp:1491 (140270390)
void PlayerCmd_switchToWeaponImmediate(scr_entref_t entref)
{
	Player_SwitchToWeapon(GetCommandPlayer(entref), true);
}

// 005C6690  g_client_script_cmd_mp.cpp:2584 (140274410)
void PlayerCmd_setEverHadWeaponAll(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	bool heldBefore = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0) != 0;
	BG_SetEverHadAllPlayerHeldWeapons(&entity->client->ps, heldBefore);
}
#endif
