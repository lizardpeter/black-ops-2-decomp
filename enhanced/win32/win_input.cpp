// enhanced/win32/win_input.cpp: the mouse turns the view by raw device counts (P0002; B0015).
//
// IN_MouseMove still reads the cursor for menus, which keep their absolute cursor, and still recentres it while the
// game has the mouse, so clicks stay in the window. What the game turns by is the raw input thread's device counts
// since the last frame (IN_MouseEvent below: the Store's CL_MouseEvent with the two movements kept apart). Store
// build only.
#ifdef T6_STORE
#define T6_SOURCE "win32/win_input.cpp"

#include "enhanced/raw_input.h"
#include "enhanced/enhanced_files.h"

#include "client/client.h"
#include "qcommon/qcommon.h"
#include "ui/ui.h"
#ifdef T6_STORE_SP
#include "ui/ui_shared.h"
#endif
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_local.h"

extern const dvar_t *r_fullscreen;
extern clientMouse_t mouseIn;                                              // client/cl_input.cpp
void Store_LUIMouseEvent(LocalClientNum_t localClientNum, int x, int y);  // client/cl_input.cpp

#ifdef T6_STORE_SP
extern int campaign_menuState;
extern char campaign_menuInfo[];
#endif

// src: the Store's CL_MouseEvent (client/cl_input.cpp, inlined in IN_MouseMove 140499A10), with the cursor's movement
// and the raw counts kept apart. A menu takes the mouse when either moved: raw reports come less often than frames
// (a 1000 Hz mouse against a game at 1000 fps or more), so on most frames of a moving mouse the counts are 0 while the
// cursor has moved; deciding by the counts alone handed those frames to the game, which recentred the cursor, and the
// menu cursor stuck to the middle of the window. The game accumulates the raw counts only, as before (P0002).
static int IN_MouseEvent(LocalClientNum_t localClientNum, int x, int y, int cursorDx, int cursorDy, int rawDx,
                         int rawDy)
{
	if (s_hiResShot.active)
		return 1;
	clientUIActive_t *clientUIActive = CL_GetLocalClientUIGlobals(localClientNum);
	UI_UpdateMouseScreenPosition(localClientNum, x, y);
	if (cursorDx || cursorDy || rawDx || rawDy)
	{
		bool tookIt = false;
#ifdef T6_STORE_SP  // the campaign's own test: not in menu state 8, nor when the open menu says so
		void *menu = 0;
		const bool menuTakes = (clientUIActive->keyCatchers & 0x48) && campaign_menuState != 8 &&
			(!(menu = Menu_GetFocused(reinterpret_cast<UiContext *>(campaign_menuInfo))) || *(int *)((char *)menu + 0xBC) < 0);
		if (menuTakes)
#else
		if ((clientUIActive->keyCatchers & 0x48) && !UI_KeysBypassMenu(localClientNum))
#endif
		{
			UI_MouseEvent(localClientNum, x, y);
			tookIt = true;
		}
		if (clientUIActive->keyCatchers & 0x10)
		{
			Store_LUIMouseEvent(localClientNum, x, y);
			return 0;
		}
		if (tookIt)
			return 0;
	}
	IN_ShowSystemCursor(0);
	mouseIn.mouseDx[mouseIn.mouseIndex] += rawDx;
	mouseIn.mouseDy[mouseIn.mouseIndex] += rawDy;
	return 1;
}

T6_STATIC WinMouseVars_t s_wmv T6_AT("", "s_wmv");
T6_STATIC int window_center_x T6_AT("", "window_center_x");
T6_STATIC int window_center_y T6_AT("", "window_center_y");

void IN_MouseMove()
{
	// The enhanced build turns the view only by raw counts; there is no quiet fallback to the cursor.
	if (!IN_StartRawInput())
		Com_Error(ERR_FATAL, "\x15" "Raw mouse input could not be registered (Windows error %u). The enhanced build "
		                     "needs it: remove XINPUT1_4.dll and " T6_ENHANCED_DLL_A " to play without it.",
		          IN_RawInputError());
	IN_TimeWindowMessages();
	int rawDx, rawDy;
	IN_TakeRawMouse(&rawDx, &rawDy);  // always: counts never wait for a later frame
	if (GetForegroundWindow() != g_wv.hWnd)
		return;
	POINT curPos;
	if (!GetCursorPos(&curPos))
		curPos = s_wmv.oldPos;  // never consume an uninitialized cursor position
	if (Dvar_GetInt(r_fullscreen) == 1)
		IN_ClampMouseMove(&curPos);
	int dx = curPos.x - s_wmv.oldPos.x;
	int dy = curPos.y - s_wmv.oldPos.y;
	if (dx || dy || rawDx || rawDy)
		Com_LocalClient_LastInput_Set(Com_LocalClients_GetPrimary(), LAST_INPUT_MOUSEMOVE);
	s_wmv.oldPos.x = curPos.x;
	s_wmv.oldPos.y = curPos.y;
	ScreenToClient(g_wv.hWnd, &curPos);
	// menus use the cursor's position (and whether the mouse moved); the game adds the counts to mouseIn
	g_wv.recenterMouse = IN_MouseEvent(LOCAL_CLIENT_0, curPos.x, curPos.y, dx, dy, rawDx, rawDy);
	if (g_wv.recenterMouse && (dx || dy))
	{
		IN_RecenterMouse();
		s_wmv.oldPos.x = window_center_x;
		s_wmv.oldPos.y = window_center_y;
	}
}
#endif
