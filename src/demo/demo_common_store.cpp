// demo/demo_common.cpp, demo_camera.cpp, demo_highlightreel.cpp and demo_ui.cpp (CoDMPServer_PC: demo_*.obj), the Store
// build's functions: whether films are made, their commands, the free camera and the theater's HUD.
#ifdef T6_STORE
#define T6_SOURCE "demo/demo_common.cpp"

#include <stdlib.h>

#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "live/live_stats_store.h"
#include "qcommon/com_gamemodes_store.h"
#include "t6_static.h"
#include "ui/ui.h"

enum demoRestorePoint
{
	DEMO_RESTORE_POINT_START = 0,
	DEMO_RESTORE_POINT_END = 1,
};

extern const dvar_t *demo_enabled;
extern const dvar_t *demo_recordPrivateMatch;
bool G_ExitAfterConnectPaths();
void Demo_WriteDemoPreviewPoint(LocalClientNum_t localClientNum, demoRestorePoint point);
void Demo_PreviewSegment(LocalClientNum_t localClientNum, int segmentIndex);
void CG_CalcFov(LocalClientNum_t localClientNum, float fov);
void AnglesToAxis(const vec3_t &angles, vec3_t *const axis);
bool Menu_IsMenuOpenAndVisible(LocalClientNum_t localClientNum, const char *menuName);
bool Live_IsSystemUiActive(ControllerIndex_t controllerIndex);
extern "C" int store_uiRefresh_menuType;

// 00909370  demo/demo_common.cpp:2285 (1405D9D10): films are made of online matches; of private ones when that's on too
bool Demo_IsEnabled()
{
	if (G_ExitAfterConnectPaths() || !Com_SessionMode_IsMode(SESSIONMODE_ONLINE))
		return false;
	if (!Com_GameMode_IsMode(GAMEMODE_PRIVATE_MATCH))
		return Store_DvarGetBool(demo_enabled);
	return Store_DvarGetBool(demo_enabled) && Store_DvarGetBool(demo_recordPrivateMatch);
}

// 0090A5B0  demo/demo_common.cpp:966 (1405D6920): "demo_previewsegment [segment]", the clip or one piece of it
void Demo_PreviewSegment_f()
{
	if ((Cmd_Argc() != 1 && Cmd_Argc() != 2) || demo.state != DEMO_STATE_PLAYING)
		return;
	int segmentIndex = -1;
	if (Cmd_Argc() == 2)
	{
		segmentIndex = atoi(Cmd_Argv(1));
		if (segmentIndex < 0 || segmentIndex >= demo.playback->segmentCount)
			return;
		if (!demo.playback->previewAllSegments)
			Demo_WriteDemoPreviewPoint(LOCAL_CLIENT_0, DEMO_RESTORE_POINT_START);
	}
	Demo_PreviewSegment(LOCAL_CLIENT_0, segmentIndex);
}

// 00903680  demo/demo_camera.cpp:410 (1405CEFF0): the view from the free camera. Only a clip has a rolled one.
void Demo_FreeCameraCalcView(LocalClientNum_t localClientNum)
{
	cg_t *cgameGlob = cgArray;
	if (!(demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip) && !Demo_IsClipPreviewRunning())
		demo.playback->freeCameraAngles.z = 0.0f;
	CG_CalcFov(localClientNum, demo.playback->fov);
	AnglesToAxis(demo.playback->freeCameraAngles, cgameGlob->refdef.viewaxis);
	cgameGlob->refdef.vieworg = demo.playback->freeCameraOrigin;
}

// demo/demo_ui.cpp (1405F8080)
bool Demo_IsSaveMenuOpen(LocalClientNum_t localClientNum)  // name made up: inlined on the server
{
	return Menu_IsMenuOpenAndVisible(localClientNum, "demo_save_clip") ||
		Menu_IsMenuOpenAndVisible(localClientNum, "demo_save_screenshot") ||
		Menu_IsMenuOpenAndVisible(localClientNum, "screenshot_save_screen") ||
		Menu_IsMenuOpenAndVisible(localClientNum, "fileshare_slotselection_scr");
}

// demo/demo_ui.cpp (1405F7170)
bool Demo_IsDollyCamMenuOpen(LocalClientNum_t localClientNum)  // name made up: inlined on the server
{
	return Menu_IsMenuOpenAndVisible(localClientNum, "demo_dollycam_marker_options") ||
		Menu_IsMenuOpenAndVisible(localClientNum, "remove_all_markers_confirmation");
}

// demo/demo_ui.cpp (1405F8550)
bool Demo_IsErrorMenuOpen(LocalClientNum_t localClientNum)  // name made up: inlined on the server
{
	return Menu_IsMenuOpenAndVisible(localClientNum, "demo_error");
}

// 00920D60  demo/demo_ui.cpp:1209 (1405F7CE0)
bool Demo_IsPauseMenuOpen(LocalClientNum_t localClientNum)
{
	const char *menuNames[] = {
		"demo_manage_segments", "demo_button_layout", "ingameoptions", "ingameoptions_sensitivity",
		"ingameoptions_team_indicator", "ingameoptions_volume", "ingameoptions_brightness", "options_new_pc",
		"options_controls_new_pc", nullptr,
	};
	if (localClientNum == INVALID_LOCAL_CLIENT || !(clientUIActives[0].keyCatchers & KEYCATCH_UI))
		return false;
	int i = 0;
	const char *menuName = "demo_ingame";
	do
	{
		if (Menu_IsMenuOpenAndVisible(localClientNum, menuName))
			return true;
		menuName = menuNames[i++];
	} while (menuName);
	return false;
}

static inline bool UI_CheckUIVisibilityBit(LocalClientNum_t localClientNum, int bit)
{
	return (sharedUiInfo.visibilityBits[localClientNum] >> bit) & 1;
}

// 00488A80  cgame_mp/cg_scoreboard_mp.cpp:1380 (inlined): the scoreboard, or a menu that comes up from it
static inline bool CG_IsScoreboardDisplayed()
{
	return store_uiRefresh_menuType >= 8 && store_uiRefresh_menuType <= 10;
}

// 00920F50  demo/demo_ui.cpp:87 (1405F5F70). The Store's also keeps the controls away under a system menu.
bool Demo_ShouldDrawDemoControlsHUD(LocalClientNum_t localClientNum)
{
	if (Demo_IsSaveMenuOpen(localClientNum) || Demo_IsDollyCamMenuOpen(localClientNum) ||
		Demo_IsErrorMenuOpen(localClientNum) || Demo_IsPauseMenuOpen(localClientNum) || CG_IsScoreboardDisplayed())
		return false;
	if (Live_IsSystemUiActive(Com_LocalClient_GetControllerIndex(localClientNum)) ||
		(clientUIActives[0].keyCatchers & 0x10))
		return false;
	return !UI_CheckUIVisibilityBit(localClientNum, 22) && !UI_CheckUIVisibilityBit(localClientNum, 34) &&
		!UI_CheckUIVisibilityBit(localClientNum, 26);
}
#endif
