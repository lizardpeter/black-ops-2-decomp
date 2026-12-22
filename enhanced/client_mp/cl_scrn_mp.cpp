// client_mp/cl_scrn_mp.cpp, enhanced: the menus' and the loading screens' frame rates are settings (P0021; B0049).
//
// The original updates the screen below CA_ACTIVE at most every 16 ms in the menus (62.5 fps) and every 33 ms while
// loading, on the millisecond clock, whatever com_maxfps says. Here each has its own cap, timed on the performance
// counter like the gameplay cap (P0006), so 144 is 144:
// - com_menuMaxFps (default 240): the menus, below CA_LOADING;
// - com_loadingMaxFps (default 240; the original's is 30): connecting past CA_LOADING and loading.
// 0 is no cap of its own (com_maxfps only).
// A frame the cap holds back draws nothing and gives the CPU away (Sleep(0)), as the original's. The caps start a
// new cadence when one falls more than a frame behind. Everything else is the original's (src/client_mp/
// cl_scrn_mp.cpp). Store build only.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/cl_scrn_mp.cpp"

#include "cgame/cg_local.h"
#include "client/client.h"
#include "gfx_d3d/r_dx.h"
#include "qcommon/threads.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"

#include <windows.h>

struct sysEvent_t
{
	int evTime;
	int evType;
	int evValue;
	int evValue2;
	int evPtrLength;
	void *evPtr;
};
sysEvent_t Sys_GetEvent();

extern int com_errorEntered;
extern const dvar_t *long_blocking_call;
void R_SyncRenderThread();
void R_UpdateFontAtlas();  // gfx_d3d/r_font.cpp, enhanced (P0120)
void CL_SetupViewport();
void SND_PossiblyUpdate(int mask);
void SCR_UpdateFrame();
void Store_UI_LuiRefreshA(int);

T6_GLOBAL int scr_initialized;
T6_STATIC bool updateScreenCalled T6_AT("", "updateScreenCalled");
T6_STATIC int s_lastUpdateScreenTime T6_AT("", "s_lastUpdateScreenTime");

static const dvar_t *com_menuMaxFps;
static const dvar_t *com_loadingMaxFps;
static long long s_screenFrequency;  // performance counter ticks per second (0 until first needed)
static long long s_nextScreen;       // the counter when the screen may next be updated below CA_ACTIVE (0: now)

// Whether the screen may be updated now below CA_ACTIVE, under the menus' or the loading screens' cap; if so, the
// next update's time is set.
static bool SCR_ScreenDue(bool loading)
{
	if (!com_menuMaxFps)
	{
		com_menuMaxFps = _Dvar_RegisterInt("com_menuMaxFps", 240, 0, 1000, 1,
		                                   "Cap the menus' frames per second (0: com_maxfps only)");
		com_loadingMaxFps = _Dvar_RegisterInt("com_loadingMaxFps", 240, 0, 1000, 1,
		                                      "Cap the loading screen's frames per second (0: com_maxfps only)");
	}
	const int maxFps = Dvar_GetInt(loading ? com_loadingMaxFps : com_menuMaxFps);
	if (maxFps <= 0)
	{
		s_nextScreen = 0;
		return true;
	}
	if (!s_screenFrequency)
	{
		LARGE_INTEGER frequency;
		QueryPerformanceFrequency(&frequency);
		s_screenFrequency = frequency.QuadPart;
	}
	LARGE_INTEGER counter;
	QueryPerformanceCounter(&counter);
	const long long now = counter.QuadPart;
	const long long period = s_screenFrequency / maxFps;
	if (s_nextScreen && now < s_nextScreen)
		return false;
	s_nextScreen = (s_nextScreen && now - s_nextScreen < period) ? s_nextScreen + period : now + period;
	return true;
}

// 1401BE780 (faithful: src/client_mp/cl_scrn_mp.cpp)
void SCR_UpdateScreen()
{
	if (updateScreenCalled)
		return;
	int now = s_lastUpdateScreenTime;
	const connstate_t state = clientUIActives[0].connectionState;
	if (state < CA_ACTIVE)
	{
		now = Sys_Milliseconds();
		if (!SCR_ScreenDue(state >= CA_LOADING))
		{
			Sleep(0);
			return;
		}
	}
	else
		s_nextScreen = 0;
	s_lastUpdateScreenTime = now;
	if (DX(needResizeBuffers) && Sys_IsMainThread())
	{
		R_SyncRenderThread();
		DX(needResizeBuffers) = false;
		DX(doResizeBuffers) = true;
		do
			Sleep(1);
		while (DX(doResizeBuffers));
		cls.vidConfig = vidConfig;
		if (cgsArray)
		{
			cgsArray->viewX = 0;
			cgsArray->viewY = 0;
			cgsArray->viewWidth = cls.vidConfig.displayWidth;
			cgsArray->viewHeight = cls.vidConfig.displayHeight;
			cgsArray->viewAspect = cls.vidConfig.aspectRatioWindow;
		}
		CL_SetupViewport();
		return;
	}
	if (Sys_IsMainThread())
		R_UpdateFontAtlas();
	Sys_SetRenderEvent();
	if (((state == CA_CONNECTED || state == CA_SENDINGSTATS) && (clientUIActives[0].flags & 8)) || state == CA_LOADING)
	{
		while (Sys_GetEvent().evType)
		{
		}
	}
	int errorEntered = com_errorEntered;
	if (errorEntered && Dvar_GetBool(long_blocking_call))
		errorEntered = 0;
	if (scr_initialized && !errorEntered)
	{
		updateScreenCalled = true;
		if (r_glob.remoteScreenUpdateNesting > 0 && r_glob.remoteScreenUpdateLUI > 0)
			Store_UI_LuiRefreshA(0);
		SND_PossiblyUpdate(0xF);
		SCR_UpdateFrame();
		updateScreenCalled = false;
	}
}

// ---- the console (P0026) ---------------------------------------------------------------------------------------------

void CG_DrawChangelistMismatch(LocalClientNum_t localClientNum);  // cgame/cg_draw_debug.cpp
void Con_DrawConsole(LocalClientNum_t localClientNum);            // client/cl_console.cpp
void R_AddCmdProjectionSet2DInternal();
void R_AddCmdSetViewportValuesInternal(int x, int y, int width, int height);
void store_1400D05C0(LocalClientNum_t localClientNum);
extern const dvar_t *cg_draw2D;

// 1401BC660: the original's (src/client_mp/cl_scrn_mp.cpp), whose Con_DrawConsole now reaches the whole
// Con_DrawSolidConsole (enhanced/client/cl_console.cpp): the output window and the input line are drawn again.
void Con_RegisterDvars_Enhanced();  // enhanced/client/cl_console.cpp

void CL_DrawScreen(LocalClientNum_t localClientNum)
{
	Con_RegisterDvars_Enhanced();
	R_AddCmdSetViewportValuesInternal(0, 0, cls.vidConfig.displayWidth, cls.vidConfig.displayHeight);
	R_AddCmdProjectionSet2DInternal();
	CG_DrawChangelistMismatch(localClientNum);
	store_1400D05C0(localClientNum);
	if (Dvar_GetBool(cg_draw2D))
	{
	}
	Con_DrawConsole(localClientNum);
}
#endif
