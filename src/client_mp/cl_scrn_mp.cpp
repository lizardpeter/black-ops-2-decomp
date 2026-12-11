// client_mp/cl_scrn_mp.cpp (CoDMPServer_PC: cl_scrn_mp.obj)
//
// The screen update. So far SCR_UpdateScreen, the client frame's last step.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\client_mp\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "cl_scrn_mp.cpp"
#define T6_SOURCE "client_mp/cl_scrn_mp.cpp"

#include "cgame/cg_local.h"
#include "client/client.h"
#include "gfx_d3d/r_dx.h"
#include "qcommon/threads.h"
#include "t6_assert.h"
#include "t6_static.h"
#include "universal/dvar.h"
#include "win32/win_shared.h"

#include <windows.h>

int R_TextHeight(Font_s *font);
void R_AddCmdDrawTextInternal(const char *text, int maxChars, Font_s *font, float x, float y, float xScale,
                              float yScale, float rotation, const vec4_t &color, int style);

// 0050FD50  client_mp/cl_scrn_mp.cpp:158
// string in the console font with its top at (x, y) (the text is drawn from its baseline, a line lower).
void SCR_DrawSmallStringExt(int x, int y, const char *string, const vec4_t &setColor)
{
	const int lineHeight = R_TextHeight(cls.consoleFont);
	R_AddCmdDrawTextInternal(string, 0x7FFFFFFF, cls.consoleFont, (float)x, (float)lineHeight + (float)y, 1.0f, 1.0f,
	                         0.0f, setColor, 0);
}

void CG_DrawChangelistMismatch(LocalClientNum_t localClientNum);  // cgame/cg_draw_debug.cpp
void Con_DrawConsole(LocalClientNum_t localClientNum);            // client/cl_console.cpp
void R_AddCmdProjectionSet2DInternal();
#ifdef T6_STORE
void R_AddCmdSetViewportValuesInternal(int x, int y, int width, int height);
// In Demo_DrawProfile's place, with the local client: the frame rate in the extra big font when its dvar is set
void store_1400D05C0(LocalClientNum_t localClientNum);
#else
void CL_SetFullScreenViewport();
void CG_DrawFullScreenDebugOverlays(LocalClientNum_t localClientNum);
void CG_DrawUpperRightDebugInfo(LocalClientNum_t localClientNum);
void CG_DrawHostDebugInfo(LocalClientNum_t localClientNum);
void CG_DrawVersion(LocalClientNum_t localClientNum);
void Demo_DrawProfile();
void DevGui_Draw(LocalClientNum_t localClientNum);
void PIXBeginNamedEvent(int color, const char *name, ...);  // gfx_d3d/r_utils.cpp
extern "C" __declspec(dllimport) int __stdcall D3DPERF_EndEvent();
extern const dvar_t *cg_drawVersion;
#endif
extern const dvar_t *cg_draw2D;

// 00510050  client_mp/cl_scrn_mp.cpp:408 (Store MP 1401BC660)
// What's drawn over everything at full screen: the debug text in the corners, the version, then the console (and on
// the server the dev GUI). The Store keeps the changelist warning and a frame rate; its console draws nothing.
void CL_DrawScreen(LocalClientNum_t localClientNum)
{
#ifdef T6_STORE
	R_AddCmdSetViewportValuesInternal(0, 0, cls.vidConfig.displayWidth, cls.vidConfig.displayHeight);  // CL_SetFullScreenViewport
	R_AddCmdProjectionSet2DInternal();
	CG_DrawChangelistMismatch(localClientNum);
	store_1400D05C0(localClientNum);
	if (Dvar_GetBool(cg_draw2D))
	{
		// cg_drawVersion's test and CG_DrawVersion are compiled out
	}
	Con_DrawConsole(localClientNum);
#else
	PIXBeginNamedEvent(-1, "CL_DrawScreen");
	CL_SetFullScreenViewport();
	R_AddCmdProjectionSet2DInternal();
	if (CL_GetLocalClientConnectionState(localClientNum) == CA_ACTIVE)
	{
		CG_DrawFullScreenDebugOverlays(localClientNum);
		CG_DrawUpperRightDebugInfo(localClientNum);
	}
	if (CL_GetLocalClientConnectionState(localClientNum) != CA_ACTIVE)
		CG_DrawHostDebugInfo(localClientNum);
	CG_DrawChangelistMismatch(localClientNum);
	Demo_DrawProfile();
	if (Dvar_GetBool(cg_draw2D) && Dvar_GetBool(cg_drawVersion))
		CG_DrawVersion(localClientNum);
	Con_DrawConsole(localClientNum);
	DevGui_Draw(localClientNum);
	if (Sys_IsRenderThread())
		D3DPERF_EndEvent();
#endif
}

#ifdef T6_STORE
// sysEvent_t (win32/win_local.h): the x64 layout, evPtr aligned to 8
struct sysEvent_t
{
	int evTime;
	int evType;  // sysEventType_t: SE_NONE (0) when the queue is empty
	int evValue;
	int evValue2;
	int evPtrLength;
	void *evPtr;
};
static_assert(sizeof(sysEvent_t) == 0x20, "sysEvent_t (x64)");
sysEvent_t Sys_GetEvent();

extern int com_errorEntered;
extern const dvar_t *long_blocking_call;
void R_SyncRenderThread();
void CL_SetupViewport();
void SND_PossiblyUpdate(int mask);
void SCR_UpdateFrame();
void Store_UI_LuiRefreshA(int);

T6_GLOBAL int scr_initialized;
T6_STATIC bool updateScreenCalled T6_AT("", "updateScreenCalled");
T6_STATIC int s_lastUpdateScreenTime T6_AT("", "s_lastUpdateScreenTime");

// 00511320  client_mp/cl_scrn_mp.cpp:1610
// Store MP 1401BE780, ZM 1401C01E0. Below CA_ACTIVE (the menus, connecting and loading) the screen is updated at most
// every 16 ms, every 33 ms from CA_LOADING (the server's 17); a call in between only gives the CPU away (NET_Sleep(0):
// Sleep(0)) (B0049). A resize the render thread asked for is finished here on the main thread. Otherwise the render
// thread is woken, Windows' messages are pumped while loading, and the frame is updated unless an error is being
// handled. The Store revision: Sys_Milliseconds, Sys_SetRenderEvent, Sys_LoadingKeepAlive, CG_InitScreenDimensions,
// CL_GetScreenDimensions and SND_Update inlined; the message pump also while connected or sending stats when the
// client's flag 8 is set; and a LUI refresh first while another thread is having the screen updated with LUI.
void SCR_UpdateScreen()
{
	if (updateScreenCalled)
		return;
	int now = s_lastUpdateScreenTime;
	const connstate_t state = clientUIActives[0].connectionState;
	if (state < CA_ACTIVE)
	{
		const int minMsec = state >= CA_LOADING ? 33 : 16;
		now = Sys_Milliseconds();
		if (now - s_lastUpdateScreenTime < minMsec && now - s_lastUpdateScreenTime >= 0)
		{
			Sleep(0);  // NET_Sleep(0)
			return;
		}
	}
	s_lastUpdateScreenTime = now;
	if (DX(needResizeBuffers) && Sys_IsMainThread())
	{
		R_SyncRenderThread();
		DX(needResizeBuffers) = false;
		DX(doResizeBuffers) = true;
		do
			Sleep(1);  // NET_Sleep(1)
		while (DX(doResizeBuffers));
		cls.vidConfig = vidConfig;
		if (cgsArray)  // CG_InitScreenDimensions(Com_LocalClients_GetPrimary()), CL_GetScreenDimensions inlined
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
	Sys_SetRenderEvent();
	if (((state == CA_CONNECTED || state == CA_SENDINGSTATS) && (clientUIActives[0].flags & 8)) || state == CA_LOADING)
	{
		while (Sys_GetEvent().evType)  // Sys_LoadingKeepAlive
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
		SND_PossiblyUpdate(0xF);  // SND_Update
		SCR_UpdateFrame();
		updateScreenCalled = false;
	}
}
#endif
