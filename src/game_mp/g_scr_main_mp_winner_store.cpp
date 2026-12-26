// game_mp/g_scr_main_mp.cpp: winner configstrings, map heading and game mode queries.
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "qcommon/com_gamemodes_store.h"
#include <stdlib.h>

// name made up: the two scripts use opposite signs so teams and player numbers do not overlap.
static void SetScriptWinner(int winner)
{
	char info[1024];
	SV_GetConfigstring(0x15, info, sizeof(info));
	const char *value = va("%i", winner);
	if (I_stricmp(Info_ValueForKey(info, "winner"), value))
	{
		Info_SetValueForKey(info, "winner", value);
		SV_SetConfigstring(0x15, info);
	}
}

// 0061FE90  g_scr_main_mp.cpp:9243 (1402E0780)
void GScr_GetNorthYaw()
{
	char northYawString[32];
	SV_GetConfigstring(0x422, northYawString, sizeof(northYawString));
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, static_cast<float>(atof(northYawString)));
}

// 00621E60  g_scr_main_mp.cpp:10103 (1402E2DF0)
void GScr_SetWinningPlayer()
{
	const gentity_t *player = Scr_GetEntity(0);
	SetScriptWinner(static_cast<int>(static_cast<unsigned>(player->s.number) + 1));
}

// 00621F00  g_scr_main_mp.cpp:10133 (1402E2F10)
void GScr_SetWinningTeam()
{
	unsigned team = Scr_GetTeam(SCRIPTINSTANCE_SERVER, 0);
	SetScriptWinner(static_cast<int>(0u - team));
}

// 00623F30  g_scr_main_mp.cpp:11696 (1402E69F0)
void Scr_IsSplitscreen()
{
	// Both paths of the inlined session-mode check push zero in the Store.
	Scr_AddBool(SCRIPTINSTANCE_SERVER, false);
}

// 00623F70  g_scr_main_mp.cpp:11721 (1402E6A70)
void Scr_IsLocalGame()
{
	Scr_AddBool(SCRIPTINSTANCE_SERVER, Com_GameMode_IsMode(GAMEMODE_LOCAL_SPLITSCREEN));
}
#endif
