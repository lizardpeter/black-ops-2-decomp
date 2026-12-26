// game_mp/g_client_script_cmd_mp.cpp, Store builds: player weapon states, spotting and revival.
#ifdef T6_STORE
#include "game_mp/g_client_script_cmd_mp_store.h"
#include "bgame/bg_weapons_store.h"
#include "game/g_script_args_store.h"

// 005C3160  g_client_script_cmd_mp.cpp:834 (14026E490)
void PlayerCmd_IsFiring(scr_entref_t entref)
{
	int state = GetCommandPlayer(entref)->client->ps.weaponstate;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (state >= 6 && state <= 8) || (state >= 19 && state <= 21) || state == 40);
}

// 005C3280  g_client_script_cmd_mp.cpp:845 (14026E5A0)
void PlayerCmd_IsMeleeing(scr_entref_t entref)
{
	int state = GetCommandPlayer(entref)->client->ps.weaponstate;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, state >= 19 && state <= 21);
}

// 005C3390  g_client_script_cmd_mp.cpp:856 (14026E6A0)
void PlayerCmd_IsSwitchingWeapons(scr_entref_t entref)
{
	int state = GetCommandPlayer(entref)->client->ps.weaponstate;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, state >= 1 && state <= 5);
}

// 005C34B0  g_client_script_cmd_mp.cpp:867 (14026E7A0)
void PlayerCmd_IsReloading(scr_entref_t entref)
{
	int state = GetCommandPlayer(entref)->client->ps.weaponstate;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, state >= 11 && state <= 18);
}

// 005C35E0  g_client_script_cmd_mp.cpp:888 (14026E8A0)
void PlayerCmd_IsThrowingGrenade(scr_entref_t entref)
{
	int state = GetCommandPlayer(entref)->client->ps.weaponstate;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, state >= 22 && state <= 29);
}

// 005C46D0  g_client_script_cmd_mp.cpp:1396 (14026FE80)
void PlayerCmd_getOffhandSecondaryClass(scr_entref_t entref)
{
	playerState_s &ps = GetCommandPlayer(entref)->client->ps;
	Scr_AddConstString(SCRIPTINSTANCE_SERVER,
	                   ps.offhandSecondary == PLAYER_OFFHAND_SECONDARY_FLASH ? scr_const.flash : scr_const.smoke);
}

// 005C4C60  g_client_script_cmd_mp.cpp:1530 (140270670)
void PlayerCmd_WeaponPlayEjectBrass(scr_entref_t entref)
{
	playerState_s &ps = GetCommandPlayer(entref)->client->ps;
	int index = ps.predictableEventSequence & 3;
	ps.predictableEvents[index] = 0x26;  // EV_EJECT_BRASS
	ps.predictableEventParms[index] = 0;
	ps.predictableEventSequence = static_cast<unsigned char>(ps.predictableEventSequence + 1);
}

// 005C4D10  g_client_script_cmd_mp.cpp:1547 (140270750)
void PlayerCmd_getLockOnRadius(scr_entref_t entref)
{
	playerState_s &ps = GetCommandPlayer(entref)->client->ps;
	Scr_AddInt(SCRIPTINSTANCE_SERVER, BG_GetWeaponDef(ps.weapon)->lockOnRadius);
}

// 005C4DC0  g_client_script_cmd_mp.cpp:1567 (140270850)
void PlayerCmd_getLockOnSpeed(scr_entref_t entref)
{
	playerState_s &ps = GetCommandPlayer(entref)->client->ps;
	Scr_AddInt(SCRIPTINSTANCE_SERVER, BG_GetWeaponDef(ps.weapon)->lockOnSpeed);
}

// 005D2F30  g_client_script_cmd_mp.cpp:2358 (140273B00)
void PlayerCmd_inventoryButtonPressed(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, client->button_bitsSinceLastFrame.testBit(53) || client->button_bits.testBit(53));
}

// 005C60A0  g_client_script_cmd_mp.cpp:2436 (140273C70)
void PlayerCmd_playerADS(scr_entref_t entref)
{
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, GetCommandPlayer(entref)->client->ps.fWeaponPosFrac);
}

// 005C6150  g_client_script_cmd_mp.cpp:2454 (140273D70)
void PlayerCmd_pingPlayer(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	client->ps.eFlags |= 0x400000;
	client->compassPingTime = static_cast<int>(static_cast<unsigned>(level.time) + 3000);
}

// 005C6310  g_client_script_cmd_mp.cpp:2492 (140273F30)
void PlayerCmd_GetViewmodel(scr_entref_t entref)
{
	int model = GetCommandPlayer(entref)->client->viewmodelIndex;
	Scr_AddConstString(SCRIPTINSTANCE_SERVER, sv.configstrings[CS_MODELS + model]);
}

// 005C8F10  g_client_script_cmd_mp.cpp:4280 (140279250)
void PlayerCmd_UndoLastStand(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	ent->client->revive = 0;
	ent->client->lastStand = 0;
	ent->client->lastStandTime = 0;
	level.clients[ent->s.number].lastStandStartTime = 0;
	level.clients[ent->s.number].beingRevived = 0;
}

// 005C91B0  g_client_script_cmd_mp.cpp:4375 (140279450)
void PlayerCmd_TurnedHuman(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	level.clients[ent->s.number].turnedHumanTime = level.time;
}

// 005CA940  g_client_script_cmd_mp.cpp:5099 (14027B820)
void PlayerCmd_SetCurrentSpectatorClient(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	gentity_t *target = Scr_GetEntity(0);
	ent->client->spectatorClient = target->s.clientNum;
}

// 005CE800  g_client_script_cmd_mp.cpp:6630 (140280CE0)
void PlayerCmd_SetOffhandVisible(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	level.clients[ent->s.number].offhandWeaponVisible = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
}

// 005CF370  g_client_script_cmd_mp.cpp:6958 (140281CF0)
void PlayerCmd_StartRevive(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	ent->client->revive = 1;
	ent->client->ps.pm_type = 8;  // PM_REVIVEE
	level.clients[ent->s.number].beingRevived = 1;
}

// 005CF430  g_client_script_cmd_mp.cpp:6978 (140281DC0)
void PlayerCmd_StopRevive(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	ent->client->revive = 0;
	ent->client->ps.pm_type = 7;  // PM_LASTSTAND
	level.clients[ent->s.number].beingRevived = 0;
}

// 005CFFA0  g_client_script_cmd_mp.cpp:7329 (140282970)
void PlayerCmd_SetLastStandPrevWeap(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	ent->client->ps.lastStandPrevWeapon = weapon;
}

// 005D0610  g_client_script_cmd_mp.cpp:7542 (140283240)
void PlayerCmd_ReLinkToTurret(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	gentity_t *turret = Scr_GetEntity(0);
	ent->client->ps.viewlocked_entNum = static_cast<short>(turret->s.number);
	ent->client->ps.eFlags |= 0x300;
}

// 005D1170  g_client_script_cmd_mp.cpp:7866 (140284060)
void PlayerCmd_isCarryingTurret(scr_entref_t entref)
{
	playerState_s &ps = GetCommandPlayer(entref)->client->ps;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (ps.weapFlags & 0x1000000) != 0);
}
#endif
