// game_mp/g_client_script_cmd_mp.cpp: player movement, weapon and status commands.
#ifdef T6_STORE
#include "game_mp/g_client_script_cmd_mp_store.h"

// 005C2650  g_client_script_cmd_mp.cpp:615 (14026D050)
void PlayerCmd_setPlayerRenderOptions(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	client->ps.renderOptions = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
}

// 005C3CA0  g_client_script_cmd_mp.cpp:1065 (14026EEF0)
void PlayerCmd_forceOffhandEnd(scr_entref_t entref)
{
	auto &ps = GetCommandPlayer(entref)->client->ps;
	ps.weapFlags |= 2;
	ps.weaponstate = 0x1C;
	ps.weaponTime = 0;
	ps.weaponDelay = 0;
}

// 005C3EC0  g_client_script_cmd_mp.cpp:1114 (14026F220)
void PlayerCmd_setCurrentWeaponSpinLerp(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	client->ps.weaponSpinLerp = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0);
}

// 005C5650  g_client_script_cmd_mp.cpp:1750 (140271750)
void PlayerCmd_SetVelocity(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	vec3_t velocity;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, velocity);
	ent->client->ps.velocity = velocity;
}

// 005C5F00  g_client_script_cmd_mp.cpp:2256 (140273540)
void PlayerCmd_sprintUpRequired(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.sprintButtonUpRequired = 1;
}

// 005C95D0  g_client_script_cmd_mp.cpp:4478 (1402799D0)
void PlayerCmd_PlayerKnockback(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0) == 1)  // B1002: only 1 enables knockback.
		ent->flags &= ~8;
	else
		ent->flags |= 8;
}

// 005CBBA0  g_client_script_cmd_mp.cpp:5440 (14027D510)
void PlayerCmd_setEnterTime(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	client->enterTime = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
}

// 005CC500  g_client_script_cmd_mp.cpp:5707 (14027E000)
void PlayerCmd_SetClientThirdPerson(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	client->ps.bThirdPerson = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0) != 0;
}

// 005CCC40  g_client_script_cmd_mp.cpp:5920 (14027EB00)
void PlayerCmd_FreezeControls(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		ent->client->flags |= 4;
	else
		ent->client->flags &= ~4;
}

// 005CCCF0  g_client_script_cmd_mp.cpp:5941 (14027EBD0)
void PlayerCmd_FreezeControlsAllowLook(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		ent->client->flags |= 0x10;
	else
		ent->client->flags &= ~0x10;
}

// 005CCE50  g_client_script_cmd_mp.cpp:5962 (14027EDD0)
void PlayerCmd_DisableUsability(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->flags |= 8;
}

// 005CCEF0  g_client_script_cmd_mp.cpp:5969 (14027EE70)
void PlayerCmd_EnableUsability(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->flags &= ~8;
}

// 005CCF90  g_client_script_cmd_mp.cpp:5975 (14027EF10)
void PlayerCmd_DisableWeapons(scr_entref_t entref)
{
	auto &ps = GetCommandPlayer(entref)->client->ps;
	ps.weapFlags |= 0x80;
	if (ps.pm_flags & 0x200000)
	{
		ps.pm_flags &= ~0x200000;
		ps.jumpTime = 0;
		ps.velocity = {};
		ps.lastDtpEnd = ps.commandTime;
		ps.sprintButtonUpRequired = 0;
	}
}

// 005CD070  g_client_script_cmd_mp.cpp:5995 (14027EFF0)
void PlayerCmd_EnableWeapons(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.weapFlags &= ~0x80LL;
}

// 005CD2B0  g_client_script_cmd_mp.cpp:6032 (14027F090)
void PlayerCmd_DisableOffhandWeapons(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.weapFlags |= 0x100LL;
}

// 005CD350  g_client_script_cmd_mp.cpp:6048 (14027F130)
void PlayerCmd_EnableOffhandWeapons(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.weapFlags &= ~0x100LL;
}

// 005CD3F0  g_client_script_cmd_mp.cpp:6064 (14027F1D0)
void PlayerCmd_DisableWeaponCycling(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.weapFlags |= 0x200LL;
}

// 005CD490  g_client_script_cmd_mp.cpp:6081 (14027F270)
void PlayerCmd_EnableWeaponCycling(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.weapFlags &= ~0x200LL;
}

// 005CE1A0  g_client_script_cmd_mp.cpp:6436 (140280400)
void PlayerCmd_ResetSpreadOverride(scr_entref_t entref)
{
	auto &ps = GetCommandPlayer(entref)->client->ps;
	ps.spreadOverrideState = 1;
	ps.aimSpreadScale = 255.0f;
}

// 005CEC40  g_client_script_cmd_mp.cpp:6762 (140281330)
void PlayerCmd_EndLocationSelection(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.locationSelectionInfo = 0;
}

// 005CFB00  g_client_script_cmd_mp.cpp:7193 (1402825E0)
void PlayerCmd_ClearPerks(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	ent->client->ps.perks[0] = ent->client->ps.perks[1] = 0;
	ent->client->perks[0] = ent->client->perks[1] = 0;
}

// 005CFC00  g_client_script_cmd_mp.cpp:7214 (140282690)
void PlayerCmd_EnableInvulnerability(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.otherFlags |= 1;
}

// 005CFCA0  g_client_script_cmd_mp.cpp:7231 (140282740)
void PlayerCmd_DisableInvulnerability(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.otherFlags &= ~1;
}

// 005D03E0  g_client_script_cmd_mp.cpp:7476 (140282FC0)
void PlayerCmd_WeaponLockFree(scr_entref_t entref)
{
	auto &ps = GetCommandPlayer(entref)->client->ps;
	ps.weapLockFlags &= ~0xF;
	ps.weapLockedEntnum = ENTITYNUM_NONE;
}

// 005D04B0  g_client_script_cmd_mp.cpp:7499 (1402830A0)
void PlayerCmd_WeaponLockTargetTooClose(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		ent->client->ps.weapLockFlags |= 0x10;
	else
		ent->client->ps.weapLockFlags &= ~0x10;
}

// 005D0560  g_client_script_cmd_mp.cpp:7521 (140283170)
void PlayerCmd_WeaponLockNoClearance(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		ent->client->ps.weapLockFlags |= 0x20;
	else
		ent->client->ps.weapLockFlags &= ~0x20;
}

// 005D08F0  g_client_script_cmd_mp.cpp:7633 (1402836E0)
void PlayerCmd_LinkGuidedMissileCamera(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.eFlags2 |= 0x10040000;
}

// 005D09A0  g_client_script_cmd_mp.cpp:7652 (1402837A0)
void PlayerCmd_UnlinkGuidedMissileCamera(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.eFlags2 &= ~0x10040000;
}

// 005D0A50  g_client_script_cmd_mp.cpp:7671 (140283860)
void PlayerCmd_GPSJammerActive(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.eFlags2 |= 0x1000;
}

// 005D0B00  g_client_script_cmd_mp.cpp:7687 (140283910)
void PlayerCmd_GPSJammerInactive(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.eFlags2 &= ~0x1000;
}

// 005D0BB0  g_client_script_cmd_mp.cpp:7704 (1402839C0)
void PlayerCmd_DualGrenadesActive(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.eFlags2 |= 0x100;
}

// 005D0C60  g_client_script_cmd_mp.cpp:7720 (140283A70)
void PlayerCmd_DualGrenadesInactive(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.eFlags2 &= ~0x100;
}

// 005D0D10  g_client_script_cmd_mp.cpp:7736 (140283B20)
void PlayerCmd_SpawnProtectionActive(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.eFlags2 |= 0x200;
}

// 005D0DC0  g_client_script_cmd_mp.cpp:7752 (140283BD0)
void PlayerCmd_SpawnProtectionInactive(scr_entref_t entref)
{
	GetCommandPlayer(entref)->client->ps.eFlags2 &= ~0x200;
}

// 005D19A0  g_client_script_cmd_mp.cpp:8071 (140284A20)
void PlayerCmd_SetPlacementHint(scr_entref_t entref)
{
	gentity_t *ent = GetCommandPlayer(entref);
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		ent->client->ps.weapFlags &= ~0x2000000LL;
	else
		ent->client->ps.weapFlags |= 0x2000000LL;
}
#endif
