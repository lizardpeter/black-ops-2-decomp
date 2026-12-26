// demo/demo_common.cpp (CoDMPServer_PC: demo_common.obj), Store theater controls.
#ifdef T6_STORE
#include <stdlib.h>

#include "ddl/ddl_state.h"
#include "demo/demo.h"
#include "universal/dvar.h"

void Demo_SwitchPlayer(LocalClientNum_t localClientNum, bool anticlockwise, int clientNum);
extern const dvar_t *demo_enableDollyCam;
extern const dvar_t *demo_dollycamMarkerTimeScaleMode;
extern const dvar_t *demo_dollycamMarkerTimeScaleValue;

// game/gamerprofile.cpp: the Store profile data and setter, as in client_mp/party_store.cpp.
extern unsigned char store_profileBuffers[][0x7D3];
extern ddlState_t store_profileRootState;
bool Store_SetProfileInt(ControllerIndex_t controllerIndex, ddlState_t *state, int value, unsigned char *buffer);

// 00908E30  demo/demo_common.cpp:549 (MP 1405D5E70, ZM 1405D54E0)
void Demo_SwitchPlayer_f()
{
	if (!demo.playbackInited || Cmd_Argc() != 3)
		return;
	// Even "0" is true: the server and Store both test the direction pointer (records/bugs.tsv B0858).
	const bool anticlockwise = Cmd_Argv(1) != nullptr;
	const int clientNum = atoi(Cmd_Argv(2));
	Demo_SwitchPlayer(LOCAL_CLIENT_0, anticlockwise, clientNum);
}

// 0090AF40  demo/demo_common.cpp:1580 (MP 1405D7A60, ZM 1405D70D0)
// GamerProfile_GetInt and GamerProfile_SetInt for PROFILE_DEMO_CONTROLLER_CONFIG are inlined. With no
// explicit setting, advance to the next configuration and wrap from DEMO_CONTROLLER_CONFIG_SHOUTCASTER.
void Demo_SwitchControls_f()
{
	if (demo.state != DEMO_STATE_PLAYING)
		return;
	ddlState_t state;
	int currentConfig;
	if (Cmd_Argc() == 2)
		currentConfig = atoi(Cmd_Argv(1));
	else
	{
		const ControllerIndex_t controller = Com_LocalClient_GetControllerIndex(Com_LocalClients_GetPrimary());
		currentConfig = 0;
		if (DDL_Lookup_MoveTo(&store_profileRootState, "demo_controllerConfig", &state))
			currentConfig = DDL_GetUInt(&state, store_profileBuffers[controller]);
		currentConfig = currentConfig == 3 ? 0 : currentConfig + 1;
	}
	const ControllerIndex_t controller = Com_LocalClient_GetControllerIndex(Com_LocalClients_GetPrimary());
	if (DDL_Lookup_MoveTo(&store_profileRootState, "demo_controllerConfig", &state))
		Store_SetProfileInt(controller, &state, currentConfig, store_profileBuffers[controller]);
}

// Demo_IsCameraEditMode, Demo_IsClipPlaying and Demo_IsClipPreviewRunning are inlined in the marker commands.
static bool Demo_CanEditDollyCamMarker()
{
	return demo.state == DEMO_STATE_PLAYING && Dvar_GetBool(demo_enableDollyCam) &&
	       demo.playbackInited && demo.playback->cameraMode == DEMO_CAMERA_MODE_FREECAM &&
	       demo.playback->freeCameraMode == DEMO_FREECAM_MODE_EDIT && !demo.header.isDemoClip &&
	       demo.playback->clipState != DEMO_CLIP_PREVIEW;
}

// 0090B850  demo/demo_common.cpp:2036 (MP 1405D8C00, ZM 1405D8270)
void Demo_RepositionDollyCamMarker_f()
{
	if (Cmd_Argc() != 2 || !Demo_CanEditDollyCamMarker() || demo.playback->repositioningDollyCamMarker)
		return;
	// The server only asserts that the number is the highlighted marker (records/bugs.tsv B0859).
	(void)atoi(Cmd_Argv(1));
	demo.playback->repositioningDollyCamMarker = true;
}

// 0090B960  demo/demo_common.cpp:2104 (MP 1405D8D20, ZM 1405D8390)
void Demo_UpdateDollyCamMarkerParameters_f()
{
	if (Cmd_Argc() != 2 || !Demo_CanEditDollyCamMarker())
		return;
	const int markerNum = atoi(Cmd_Argv(1));  // no check against the marker count or capacity (B0860)
	demo.playback->dollyCamMarkers[markerNum].timeScaleMode =
	    (demoDollyCameraTimeScaleMode)Dvar_GetInt(demo_dollycamMarkerTimeScaleMode);
	demo.playback->dollyCamMarkers[markerNum].timeScaleValue = Dvar_GetFloat(demo_dollycamMarkerTimeScaleValue);
}
#endif
