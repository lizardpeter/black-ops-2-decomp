// game_mp/g_client_script_cmd_mp.cpp: player input queries and movement permissions.
#ifdef T6_STORE
#include "game_mp/g_client_script_cmd_mp_store.h"

static_assert(__builtin_offsetof(usercmd_s, lastInput) == 0x3A, "usercmd_s.lastInput");
static_assert(__builtin_offsetof(scr_const_t, freelook) == 0x2E6, "scr_const.freelook");
static_assert(__builtin_offsetof(scr_const_t, localplayers) == 0x2E8, "scr_const.localplayers");

// name made up: a press since the last frame counts even if the button was released.
static bool ButtonPressed(const gclient_t *client, unsigned bit)
{
	return client->button_bitsSinceLastFrame.testBit(bit) || client->button_bits.testBit(bit);
}

// name made up: each of the stance and movement commands returns the previous permission.
static void AllowMovement(scr_entref_t entref, int mask)
{
	gentity_t *entity = GetCommandPlayer(entref);
	bool allowed = (entity->client->ps.pm_flags & mask) == 0;
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		entity->client->ps.pm_flags &= ~mask;
	else
		entity->client->ps.pm_flags |= mask;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, allowed);
}

// 005C30B0  g_client_script_cmd_mp.cpp:824 (14026E420)
void PlayerCmd_SetHighlighted(scr_entref_t entref)
{
	// B1011: also used for enabledeathstreak and disabledeathstreak.
	GetCommandPlayer(entref);
}

// 005C38A0  g_client_script_cmd_mp.cpp:942 (14026EB90)
void PlayerCmd_IsInMoveMode(scr_entref_t entref)
{
	// B1011: deathstreakactive also points here. Both commands always return false.
	GetCommandPlayer(entref);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, false);
}

// 005C3D50  g_client_script_cmd_mp.cpp:1079 (14026EFA0)
void PlayerCmd_isUsingOffhand(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (GetCommandPlayer(entref)->client->ps.weapFlags & 0x40002) != 0);
}

// 005C5E50  g_client_script_cmd_mp.cpp:1996 (140272630)
void PlayerCmd_gamepadUsedLast(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, GetCommandPlayer(entref)->client->cmd.lastInput == LAST_INPUT_GAMEPAD);
}

// 005D23D0  g_client_script_cmd_mp.cpp:2021 (140272760)
void PlayerCmd_useButtonPressed(scr_entref_t entref)
{
	gclient_t *client = GetCommandPlayer(entref)->client;
	bool pressed = !(client->ps.pm_flags & 0x200000) && (ButtonPressed(client, 3) || ButtonPressed(client, 5));
	Scr_AddBool(SCRIPTINSTANCE_SERVER, pressed);
}

// 005D24B0  g_client_script_cmd_mp.cpp:2048 (1402728C0)
void PlayerCmd_ChangeSeatButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 28));
}

// 005D2570  g_client_script_cmd_mp.cpp:2068 (140272A00)
void PlayerCmd_attackButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 0));
}

// 005D2630  g_client_script_cmd_mp.cpp:2089 (140272B40)
void PlayerCmd_actionSlotOneButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 45));
}

// 005D26F0  g_client_script_cmd_mp.cpp:2110 (140272C80)
void PlayerCmd_actionSlotTwoButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 46));
}

// 005D27B0  g_client_script_cmd_mp.cpp:2131 (140272DC0)
void PlayerCmd_actionSlotThreeButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 47));
}

// 005D2870  g_client_script_cmd_mp.cpp:2152 (140272F00)
void PlayerCmd_actionSlotFourButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 48));
}

// 005D2930  g_client_script_cmd_mp.cpp:2173 (140273040)
void PlayerCmd_adsButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 11));
}

// 005D29F0  g_client_script_cmd_mp.cpp:2194 (140273180)
void PlayerCmd_throwButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 24));
}

// 005D2AB0  g_client_script_cmd_mp.cpp:2215 (1402732C0)
void PlayerCmd_meleeButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 2));
}

// 005D2B70  g_client_script_cmd_mp.cpp:2236 (140273400)
void PlayerCmd_sprintButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 1));
}

// 005D2C30  g_client_script_cmd_mp.cpp:2273 (140273600)
void PlayerCmd_jumpButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 10));
}

// 005D2CF0  g_client_script_cmd_mp.cpp:2294 (140273740)
void PlayerCmd_stanceButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 62));
}

// 005D2DB0  g_client_script_cmd_mp.cpp:2315 (140273880)
void PlayerCmd_fragButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 14));
}

// 005D2E70  g_client_script_cmd_mp.cpp:2337 (1402739C0)
void PlayerCmd_secondaryOffhandButtonPressed(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, ButtonPressed(GetCommandPlayer(entref)->client, 15));
}

// 005C69B0  g_client_script_cmd_mp.cpp:2682 (140274740)
void PlayerCmd_hasAGrenadePulledBack(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	if (!entity->client)
		Scr_Error(SCRIPTINSTANCE_SERVER, "Entity is not a player");
	int state = entity->client->ps.weaponstate;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (state >= 22 && state <= 24) || state == 26 || state == 27);
}

// 005C97F0  g_client_script_cmd_mp.cpp:4547 (140279C50)
void PlayerCmd_IsInVehicle(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (GetCommandPlayer(entref)->client->ps.eFlags & EF_VEHICLE_DRIVER) != 0);
}

// 005C98A0  g_client_script_cmd_mp.cpp:4569 (140279D80)
void PlayerCmd_IsRemoteControlling(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (GetCommandPlayer(entref)->client->ps.eFlags2 & 0x10000002) != 0);
}

// 005C9960  g_client_script_cmd_mp.cpp:4592 (140279EB0)
void PlayerCmd_IsWeaponViewOnlyLinked(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (GetCommandPlayer(entref)->client->ps.linkFlags & 4) != 0);
}

// 005C9A10  g_client_script_cmd_mp.cpp:4617 (140279FE0)
void PlayerCmd_AllowStand(scr_entref_t entref)
{
	AllowMovement(entref, 1 << 23);
}

// 005C9AF0  g_client_script_cmd_mp.cpp:4646 (14027A140)
void PlayerCmd_AllowCrouch(scr_entref_t entref)
{
	AllowMovement(entref, 1 << 24);
}

// 005C9BD0  g_client_script_cmd_mp.cpp:4675 (14027A2A0)
void PlayerCmd_AllowProne(scr_entref_t entref)
{
	AllowMovement(entref, 1 << 25);
}

// 005C9CB0  g_client_script_cmd_mp.cpp:4704 (14027A400)
void PlayerCmd_AllowLean(scr_entref_t entref)
{
	AllowMovement(entref, 1 << 28);
}

// 005CCDA0  g_client_script_cmd_mp.cpp:5951 (14027ECA0)
void PlayerCmd_AreControlsFrozen(scr_entref_t entref)
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, (GetCommandPlayer(entref)->client->flags & 4) != 0);
}

// 005CDA20  g_client_script_cmd_mp.cpp:6231 (14027F9B0)
void PlayerCmd_AllowADS(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	bool allowed = (entity->client->ps.weapFlags & 0x20) == 0;
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0))
		entity->client->ps.weapFlags &= ~0x20LL;
	else
	{
		playerState_s &ps = entity->client->ps;
		ps.weapFlags |= 0x20;
		int slot = ps.predictableEventSequence & 3;
		ps.predictableEvents[slot] = 0x11;
		ps.predictableEventParms[slot] = 0;
		ps.predictableEventSequence = static_cast<unsigned char>(ps.predictableEventSequence + 1);
		ps.pm_flags &= ~0x10;
	}
	Scr_AddBool(SCRIPTINSTANCE_SERVER, allowed);
}

// 005CDB30  g_client_script_cmd_mp.cpp:6264 (14027FB60)
void PlayerCmd_AllowJump(scr_entref_t entref)
{
	AllowMovement(entref, 1 << 19);
}

// 005CDC10  g_client_script_cmd_mp.cpp:6293 (14027FCC0)
void PlayerCmd_AllowSprint(scr_entref_t entref)
{
	AllowMovement(entref, 1 << 18);
}

// 005CDCF0  g_client_script_cmd_mp.cpp:6322 (14027FE20)
void PlayerCmd_AllowMelee(scr_entref_t entref)
{
	AllowMovement(entref, 1 << 29);
}

// 005CE250  g_client_script_cmd_mp.cpp:6457 (1402804C0)
void PlayerCmd_AllowSpectateTeam(scr_entref_t entref)
{
	gentity_t *entity = GetCommandPlayer(entref);
	unsigned short team = static_cast<unsigned short>(Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0));
	int mask;
	if (team == scr_const.none)
		mask = 1;
	else if (team == scr_const.freelook)
		mask = 0x400;
	else if (team == scr_const.localplayers)
		mask = 0x800;
	else
		mask = static_cast<int>(1u << (Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0) & 31));
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 1))
		entity->client->noSpectate &= ~mask;
	else
		entity->client->noSpectate |= mask;
}
#endif
