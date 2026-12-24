// client_mp/cl_scrn_mp.cpp, enhanced, for the campaign: the menus' and the loading screens' frame rates are settings
// (P0021; B0049), as in enhanced/client_mp/cl_scrn_mp.cpp.
//
// The campaign's SCR_UpdateScreen (1401ABEA0) is Store MP's (1401BE780) with these differences: the loading message
// pump looks at the primary client's flags; an error holds the screen back only once the renderer has started; and
// the render thread's event is reset after the update.
#if defined(T6_STORE) && defined(T6_STORE_SP)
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

extern int campaign_errorEntered;        // 141C1CFEC
extern int campaign_rendererStarted;     // 1427F65C4, in cls
extern vidConfig_t campaign_clsVidConfig;  // 1427FEA50, cls.vidConfig
extern HANDLE campaign_renderEvent;      // 143E563A0
extern int campaign_updateNesting;       // 1423BDDA8, r_glob.remoteScreenUpdateNesting
extern int campaign_updateLUI;           // 1423BDDB0, r_glob.remoteScreenUpdateLUI
extern int store_140E61798;              // the local client's connection state
extern const dvar_t *long_blocking_call;
void R_SyncRenderThread();
void R_UpdateFontAtlas();  // gfx_d3d/r_font.cpp, enhanced (P0120)
void CL_SetupViewport();
void SND_PossiblyUpdate(int mask);
void SCR_UpdateFrame();
void Store_UI_LuiRefreshA(int);
struct CampaignClientUI { int flags; int keyCatchers; int connectionState; int unknownC[3]; };
extern CampaignClientUI campaign_clientUIs[];  // 140BD2300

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

// 1401ABEA0
void SCR_UpdateScreen()
{
	if (updateScreenCalled)
		return;
	const LocalClientNum_t primary = Com_LocalClients_GetPrimary();
	const int state = store_140E61798;
	if (state < CA_ACTIVE)
	{
		const int now = Sys_Milliseconds();
		if (!SCR_ScreenDue(state >= CA_LOADING))
		{
			Sleep(0);
			return;
		}
		s_lastUpdateScreenTime = now;
	}
	else
		s_nextScreen = 0;
	if (DX(needResizeBuffers) && Sys_IsMainThread())
	{
		R_SyncRenderThread();
		DX(needResizeBuffers) = false;
		DX(doResizeBuffers) = true;
		do
			Sleep(1);
		while (DX(doResizeBuffers));
		campaign_clsVidConfig = vidConfig;
		if (cgsArray)
		{
			cgsArray->viewX = 0;
			cgsArray->viewY = 0;
			cgsArray->viewWidth = campaign_clsVidConfig.displayWidth;
			cgsArray->viewHeight = campaign_clsVidConfig.displayHeight;
			cgsArray->viewAspect = campaign_clsVidConfig.aspectRatioWindow;
		}
		CL_SetupViewport();
		return;
	}
	R_UpdateFontAtlas();
	SetEvent(campaign_renderEvent);
	if (((state == CA_CONNECTED || state == CA_SENDINGSTATS) && (campaign_clientUIs[primary].flags & 8)) || state == CA_LOADING)
	{
		while (Sys_GetEvent().evType)
		{
		}
	}
	bool held = false;
	if (campaign_errorEntered || !campaign_rendererStarted)
		held = !(long_blocking_call && Dvar_GetBool(long_blocking_call));
	if (scr_initialized && !held)
	{
		updateScreenCalled = true;
		if (campaign_updateNesting > 0 && campaign_updateLUI > 0)
			Store_UI_LuiRefreshA(0);
		SND_PossiblyUpdate(0xF);
		SCR_UpdateFrame();
		updateScreenCalled = false;
		ResetEvent(campaign_renderEvent);
	}
}
#endif
