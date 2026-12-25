// cgame_mp/cg_main_mp.cpp, Store build. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_scr_data_store.h"
#include "game/g_scr_main_store.h"

extern const dvar_t *g_gametype;

// 00468AE0  cgame_mp/cg_main_mp.cpp:2065 (140105D90)
void CScr_LoadGameTypeScript()
{
	char filename[64];
	Com_sprintf(filename, sizeof(filename), "%sgametypes/%s", "clientscripts/mp/", Store_DvarGetString(g_gametype));
	cg_scr_data.gametype.main = CScr_LoadScriptAndLabel(filename, "main");
	cg_scr_data.gametype.startupgametype = CScr_LoadScriptAndLabel("clientscripts/mp/_callbacks", "CodeCallback_StartGameType");
	cg_scr_data.gametype.precachegametype = CScr_LoadScriptAndLabel("clientscripts/mp/_callbacks", "CodeCallback_PrecacheGameType");
}
#endif
