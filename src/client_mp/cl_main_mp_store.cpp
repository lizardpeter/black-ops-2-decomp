// client_mp/cl_main_mp.cpp (CoDMPServer_PC: cl_main_mp.obj), the Store build's functions.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/cl_main_mp.cpp"

#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "live/live_stats_store.h"
#include "t6_static.h"
#include "ui/ui.h"

extern "C" int store_uiRefresh_menuType;
void sub_1404071C0(LocalClientNum_t localClientNum, int menu);  // UI_SetActiveMenu
extern const dvar_t *tu11_gateInGameMenusOnInitialPlayersConnectedRespondedTo;

// 00508A90  client_mp/cl_main_mp.cpp:772 (1401B50B0). The multiplayer exe reads tu11's dvar and does nothing with it.
bool CL_ShouldAllowInGameMenu(LocalClientNum_t localClientNum)
{
	if (!(clientUIActives[localClientNum].flags & 0x20) || demo.state == DEMO_STATE_PLAYING)
		return true;
	if (cgArray->matchUIVisibilityFlags & 0x1000)
		return false;
	(void)Store_DvarGetBool(tu11_gateInGameMenusOnInitialPlayersConnectedRespondedTo);
	return true;
}

// 00508B50  client_mp/cl_main_mp.cpp:797 (1401B5120): the menu key: the pause menu goes, or comes up when nothing else
// has the keys
void CL_ToggleMenu(LocalClientNum_t localClientNum)
{
	const connstate_t connectionState = clientUIActives[0].connectionState;
	cgArray->ammoFadeTime = cgArray->time;
	const int keyCatchers = clientUIActives[0].keyCatchers;
	const int menu = (keyCatchers & KEYCATCH_UI) ? store_uiRefresh_menuType : 0;  // UI_GetActiveMenu
	if (connectionState != CA_ACTIVE)
		return;
	if ((keyCatchers & KEYCATCH_UI) && menu == 3)
		sub_1404071C0(localClientNum, 0);
	else if (!keyCatchers && CL_ShouldAllowInGameMenu(localClientNum))
		sub_1404071C0(localClientNum, 3);
}
#endif
