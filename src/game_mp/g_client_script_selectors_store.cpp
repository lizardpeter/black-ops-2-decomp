// game_mp/g_client_script_cmd_mp.cpp: the script method table supplies an entity reference.
// The method supplies the client setting or location selector to the shared implementation.
#ifdef T6_STORE
#include "clientscript/cscr_vm.h"

enum dvar_cmd_t : int
{
	DVAR_CMD_AIM_LOCKON_PITCH_STRENGTH = 0,
	DVAR_CMD_AMMO_COUNTER_HIDE = 1,
	DVAR_CMD_CG_OBJECTIVE_TEXT = 2,
	DVAR_CMD_COMPASS = 3,
	DVAR_CMD_DRAW_TALK = 4,
	DVAR_CMD_FOV = 5,
	DVAR_CMD_HUD_HARDCORE = 6,
	DVAR_CMD_PLAYER_SPRINT_TIME = 7,
	DVAR_CMD_MINI_SCOREBOARD_HIDE = 8,
	DVAR_CMD_NUM_LIVES = 9,
	DVAR_CMD_PLAYER_PUSH_AMOUNT = 10,
	DVAR_CMD_PLAYER_STEP_ON_ACTORS = 11,
	DVAR_CMD_SCRIPT_MAIN_MENU = 12,
	DVAR_CMD_THIRD_PERSON = 13,
	DVAR_CMD_THIRD_PERSON_ANGLE = 14,
	DVAR_CMD_COUNT = 15,
};
void SetClientDvar(scr_entref_t entref, dvar_cmd_t selector);

// 005CC360  g_client_script_cmd_mp.cpp:5618 (14027DF30)
void PlayerCmd_SetClientAimLockonPitchStrength(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_AIM_LOCKON_PITCH_STRENGTH);
}

// 005CC380  g_client_script_cmd_mp.cpp:5625 (14027DF40)
void PlayerCmd_SetClientAmmoCounterHide(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_AMMO_COUNTER_HIDE);
}

// 005CC3A0  g_client_script_cmd_mp.cpp:5632 (14027DF50)
void PlayerCmd_SetClientCGObjectiveText(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_CG_OBJECTIVE_TEXT);
}

// 005CC3C0  g_client_script_cmd_mp.cpp:5639 (14027DF60)
void PlayerCmd_SetClientCompass(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_COMPASS);
}

// 005CC3E0  g_client_script_cmd_mp.cpp:5646 (14027DF70)
void PlayerCmd_SetClientDrawTalk(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_DRAW_TALK);
}

// 005CC400  g_client_script_cmd_mp.cpp:5653 (14027DF80)
void PlayerCmd_SetClientFOV(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_FOV);
}

// 005CC420  g_client_script_cmd_mp.cpp:5660 (14027DF90)
void PlayerCmd_SetClientHUDHardcore(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_HUD_HARDCORE);
}

// 005CC440  g_client_script_cmd_mp.cpp:5667 (14027DFA0)
void PlayerCmd_SetClientPlayerSprintTime(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_PLAYER_SPRINT_TIME);
}

// 005CC460  g_client_script_cmd_mp.cpp:5674 (14027DFB0)
void PlayerCmd_SetClientMiniScoreboardHide(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_MINI_SCOREBOARD_HIDE);
}

// 005CC480  g_client_script_cmd_mp.cpp:5681 (14027DFC0)
void PlayerCmd_SetClientNumLives(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_NUM_LIVES);
}

// 005CC4A0  g_client_script_cmd_mp.cpp:5688 (14027DFD0)
void PlayerCmd_SetClientPlayerPushAmount(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_PLAYER_PUSH_AMOUNT);
}

// 005CC4C0  g_client_script_cmd_mp.cpp:5695 (14027DFE0)
void PlayerCmd_SetClientScriptMainMenu(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_SCRIPT_MAIN_MENU);
}

// 005CC4E0  g_client_script_cmd_mp.cpp:5702 (14027DFF0)
void PlayerCmd_SetClientThirdPersonAngle(scr_entref_t entref)
{
	SetClientDvar(entref, DVAR_CMD_THIRD_PERSON_ANGLE);
}

enum locSel_t : int
{
	LOC_SEL_NONE = 0,
	LOC_SEL_ARTILLERY = 1,
	LOC_SEL_AIRSTRIKE = 2,
	LOC_SEL_MORTAR = 3,
	LOC_SEL_NAPALM = 4,
	LOC_SEL_COMLINK = 5,
};
void PlayerCmd_BeginLocationTypeSelection(scr_entref_t entref, locSel_t selector);

// 005CEB80  g_client_script_cmd_mp.cpp:6731 (1402812D0)
void PlayerCmd_BeginLocationSelection(scr_entref_t entref)
{
	PlayerCmd_BeginLocationTypeSelection(entref, LOC_SEL_NONE);
}

// 005CEBA0  g_client_script_cmd_mp.cpp:6736 (1402812E0)
void PlayerCmd_BeginLocationAirstrikeSelection(scr_entref_t entref)
{
	PlayerCmd_BeginLocationTypeSelection(entref, LOC_SEL_AIRSTRIKE);
}

// 005CEBC0  g_client_script_cmd_mp.cpp:6741 (1402812F0)
void PlayerCmd_BeginLocationMortarSelection(scr_entref_t entref)
{
	PlayerCmd_BeginLocationTypeSelection(entref, LOC_SEL_MORTAR);
}

// 005CEBE0  g_client_script_cmd_mp.cpp:6746 (140281300)
void PlayerCmd_BeginLocationArtillerySelection(scr_entref_t entref)
{
	PlayerCmd_BeginLocationTypeSelection(entref, LOC_SEL_ARTILLERY);
}

// 005CEC00  g_client_script_cmd_mp.cpp:6751 (140281310)
void PlayerCmd_BeginLocationComlinkSelection(scr_entref_t entref)
{
	PlayerCmd_BeginLocationTypeSelection(entref, LOC_SEL_COMLINK);
}

// 005CEC20  g_client_script_cmd_mp.cpp:6756 (140281320)
void PlayerCmd_BeginLocationNapalmSelection(scr_entref_t entref)
{
	PlayerCmd_BeginLocationTypeSelection(entref, LOC_SEL_NAPALM);
}

#endif
