// cgame_mp/cg_gamepad.cpp, Store build. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"

extern "C" int store_uiRefresh_menuType;  // uiInfo_s.currentMenuType, a uiMenuCommand_t
bool Demo_IsErrorDialogOpen(LocalClientNum_t localClientNum);

enum { UIMENU_SCOREBOARD_OPEN = 8 };  // uiMenuCommand_t's UIMENU_SCOREBOARD

// Key_IsCatcherActive and UI_GetActiveMenu (inlined)
static bool ScoreboardIsOpen()  // name made up
{
	return store_uiRefresh_menuType == UIMENU_SCOREBOARD_OPEN;
}
static bool AnyCatcher(LocalClientNum_t localClientNum)  // name made up
{
	return localClientNum != INVALID_LOCAL_CLIENT && clientUIActives[0].keyCatchers;
}

// 004544B0  cgame_mp/cg_gamepad.cpp:21 (1400F1E90; Demo_ShouldUpdateViewAngles 00910910 inlined). Where the server
// asks only for the demo's error dialog, the Store also has the view stand still for a screenshot.
bool CG_ShouldUpdateViewAngles(LocalClientNum_t localClientNum)
{
	if (demo.state == DEMO_STATE_PLAYING)
	{
		if (demo.playbackInited && (demo.playback->requestedForScreenshotCapture || cgArray->renderScreen))
			return false;
		if (Demo_IsErrorDialogOpen(localClientNum))
			return false;
		return !AnyCatcher(localClientNum) || ScoreboardIsOpen();
	}
	return !AnyCatcher(localClientNum) || ScoreboardIsOpen();
}
#endif
