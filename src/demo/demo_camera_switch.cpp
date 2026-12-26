// demo/demo_camera.cpp (CoDMPServer_PC: demo_camera.obj), Store theater camera switching.
#ifdef T6_STORE
#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "universal/dvar.h"

extern const dvar_t *demo_enableDollyCam;
void AxisToAngles(const vec3_t *const axis, vec3_t &angles);
void vectoangles(const vec3_t &vec, vec3_t &angles);
void EndShellShock(LocalClientNum_t localClientNum);
void Demo_UpdateDollyCamMarkerWindowVisibility(LocalClientNum_t localClientNum);
bool Demo_IsPaused();
void IK_ResetTime();
void Flame_Reset();
void Demo_ClearGhostDollyCam(LocalClientNum_t localClientNum);
void Demo_Error(LocalClientNum_t localClientNum, const char *title, const char *message);

// 009103C0  demo/demo_playback.cpp:848 (inlined)
static void Demo_SetWorldFogUseSystemTime(LocalClientNum_t localClientNum, bool useSystemTime)
{
	refdef_t &refdef = CG_GetLocalClientGlobals(localClientNum)->refdef;
	if (refdef.worldFogUseSystemTime != useSystemTime)
		refdef.worldFogSnapTransition = true;
	refdef.worldFogUseSystemTime = useSystemTime;
}

// 00903560  demo/demo_camera.cpp:226 (inlined)
static demoFreeCameraMode Demo_GetCurrentFreeCameraMode()
{
	return demo.playbackInited ? demo.playback->freeCameraMode : DEMO_FREECAM_MODE_FIRST;
}

// 00906050  demo/demo_camera.cpp:110 (MP 1405CEC10, ZM 1405CE0B0)
void Demo_SwitchCameraMode(LocalClientNum_t localClientNum, demoCameraMode newCamMode)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const demoCameraMode oldCamMode = demo.playback->cameraMode;
	if (oldCamMode == newCamMode)
		return;
	if (oldCamMode == DEMO_CAMERA_MODE_FREECAM)
		Demo_SetWorldFogUseSystemTime(localClientNum, false);
	if (newCamMode == DEMO_CAMERA_MODE_FREECAM)
	{
		Demo_SetWorldFogUseSystemTime(localClientNum, Demo_GetCurrentFreeCameraMode() != DEMO_FREECAM_MODE_DOLLY);
		demo.playback->freeCameraOrigin = demo.playback->refdef.vieworg;
		AxisToAngles(demo.playback->refdef.viewaxis, cl->viewangles);
		cl->viewangles.z = 0.0f;
		if (oldCamMode == DEMO_CAMERA_MODE_THIRDPERSON)
		{
			demo.playback->clipCameraOrigin = demo.playback->freeCameraOrigin;
			demo.playback->clipCameraAngles = cl->viewangles;
		}
		EndShellShock(localClientNum);
	}
	demo.playback->cameraMode = newCamMode;
	Demo_UpdateDollyCamMarkerWindowVisibility(localClientNum);
	if (Demo_IsPaused())
	{
		IK_ResetTime();
		Flame_Reset();  // Xbox client MAP: Demo_SwitchCameraMode 828F0670 calls 8279BE90
	}
}

// 00903580  demo/demo_camera.cpp:241 (inlined)
static demoFreeCameraMode Demo_GetNextFreeCameraMode(demoFreeCameraMode current, bool reverse)
{
	if (!demo.playbackInited)
		return DEMO_FREECAM_MODE_FIRST;
	if (reverse)
		return current == DEMO_FREECAM_MODE_FIRST ? DEMO_FREECAM_MODE_LAST : (demoFreeCameraMode)(current - 1);
	return current == DEMO_FREECAM_MODE_LAST ? DEMO_FREECAM_MODE_FIRST : (demoFreeCameraMode)(current + 1);
}

// 009062F0  demo/demo_camera.cpp:275 (MP 1405CEDB0, ZM 1405CE250)
void Demo_SwitchFreeCamMode(LocalClientNum_t localClientNum, bool anticlockwise)
{
	if (!Dvar_GetBool(demo_enableDollyCam) || !Demo_IsPlaying() || (demo.playbackMode & 2) ||
	    !Demo_IsAnyFreeMoveCamera() || demo.header.isDemoClip || demo.playback->clipState == DEMO_CLIP_PREVIEW)
		return;

	const cg_t *cgameGlob = CG_GetLocalClientGlobals(localClientNum);
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
#ifdef T6_STORE_ZM
	// Only Zombies restores the preceding marker when leaving a dolly segment. At the time of an
	// exact marker hit it still uses the preceding one, as in Demo_GetDollyCamMarkerForTime.
	if (Demo_GetCurrentFreeCameraMode() == DEMO_FREECAM_MODE_DOLLY)
	{
		const int count = demo.playback->dollyCamMarkerCount;
		int next = 0;
		while (next < count && demo.playback->dollyCamMarkers[next].time < cgameGlob->time)
			++next;
		if (next > 0 && next < count)
		{
			const demoDollyCameraMarker &marker = demo.playback->dollyCamMarkers[next - 1];
			demo.playback->freeCameraOrigin = marker.origin;
			vec3_t direction;
			for (int i = 0; i < 3; ++i)
				direction[i] = marker.forward[i] - marker.origin[i];
			vectoangles(direction, demo.playback->freeCameraAngles);
			demo.playback->freeCameraVelocity = {};
		}
	}
#endif
	demoFreeCameraMode mode = Demo_GetNextFreeCameraMode(Demo_GetCurrentFreeCameraMode(), !anticlockwise);
	if (mode == DEMO_FREECAM_MODE_EDIT)
	{
		if (demo.playback->clipState == DEMO_CLIP_RECORD_CONTINUOUS ||
		    demo.playback->clipState == DEMO_CLIP_RECORD_UNCOMPRESSED_SNAPHOT)
			mode = Demo_GetNextFreeCameraMode(mode, !anticlockwise);
		else
		{
			demo.playback->gameExtraCamActiveState = cgameGlob->extraCamActive;
			demo.playback->gameExtraCamOrigin = cgameGlob->extraCamOrigin;
			demo.playback->gameExtraCamAngles = cgameGlob->extraCamAngles;
		}
	}
	if (mode == DEMO_FREECAM_MODE_DOLLY)
	{
		// The mode change continues if Demo_Error returns without a marker (records/bugs.tsv B0861).
		if (demo.playback->dollyCamMarkerCount < 1)
			Demo_Error(localClientNum, "MENU_NOTICE", "MENU_DEMO_DOLLYCAM_NO_MARKERS");
		else
			Demo_ClearGhostDollyCam(localClientNum);
	}
	// Fog uses the mode being left (records/bugs.tsv B0862).
	Demo_SetWorldFogUseSystemTime(localClientNum, Demo_GetCurrentFreeCameraMode() != DEMO_FREECAM_MODE_DOLLY);
	cl->viewangles = demo.playback->freeCameraAngles;
	demo.playback->freeCameraMode = mode;
	Demo_UpdateDollyCamMarkerWindowVisibility(localClientNum);
}
#endif
