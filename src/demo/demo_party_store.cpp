// demo/demo_party.cpp, demo_common.cpp, demo_playback.cpp and demo_ui.cpp (CoDMPServer_PC: demo_*.obj), the Store
// build's functions: console commands of the theater lobby and small questions.
#ifdef T6_STORE
#define T6_SOURCE "demo/demo_party.cpp"

#include <stdlib.h>

#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "client_mp/party_local.h"
#include "demo/demo.h"
#include "t6_static.h"

extern ControllerIndex_t store_demoFileShareController;  // name made up: s_demoFileShareTaskHandle's
bool LiveFileShare_IsReady(ControllerIndex_t controllerIndex, bool checkStatus);
void Demo_AbortFileShareDownload(ControllerIndex_t controllerIndex);
void PartyHost_StartDemo(PartyData_s *party, ControllerIndex_t localControllerIndex);
void PartyHost_StopDemo(PartyData_s *party, ControllerIndex_t localControllerIndex);
const char *UI_SafeTranslateString(const char *reference);
int Demo_GetKeyFrameForJumpBack(LocalClientNum_t localClientNum, int serverTime);
void Demo_Error(LocalClientNum_t localClientNum, const char *title, const char *message);
float Demo_GetInterpolatedTimeScaleForDollyCamMarker(LocalClientNum_t localClientNum, int marker);
bool Demo_SwitchPlayerInternal(LocalClientNum_t localClientNum, bool anticlockwise, int depth, bool fromInput);
void Demo_UpdateCurrentSnapshot(LocalClientNum_t localClientNum, playerState_s *ps);
extern const dvar_t *demo_pause;
extern const dvar_t *demo_client;
extern int store_demoDownloadPhase;                // name made up: s_contentServerDownloadFileStream.currentPhase
extern int store_demoDownloadWriter;               // name made up: s_contentServerDownloadFileStream.streamBuffer.writer
extern int store_demoFileReadOffset;               // name made up: s_demoFileBuffer.readPos
void Demo_ProcessKeyFrameJump(LocalClientNum_t localClientNum, int keyFrameIndex);

bool Demo_IsPlaybackInited();  // demo_playback.cpp

// 00911000  demo/demo_playback.cpp:2693 (1405E24A0)
bool Demo_IsClipPreviewRunning()
{
	return Demo_IsPlaying() && Demo_IsPlaybackInited() && demo.playback->clipState == 4;  // DEMO_CLIP_PREVIEW
}

// 00909350  demo/demo_common.cpp:2209 (1405D9100)
void Demo_AbortFileshareDownload_f()
{
	if (!LiveFileShare_IsReady(store_demoFileShareController, false))
		Demo_AbortFileShareDownload(CONTROLLER_INDEX_0);
}

// Both commands are for the theater lobby, or for a lobby with nobody else in it.
static bool Demo_PartyCommandAllowed()  // name made up: written out in both
{
	return Com_GameMode_IsMode(GAMEMODE_THEATER) ||
		(g_lobbyData.party_systemActive && PartyClient_CountMembers(&g_lobbyData) == 1);
}

// 0090F3D0  demo/demo_party.cpp:125 (1405DE670)
void Demo_PartyPlayDemo_f()
{
	if (Demo_PartyCommandAllowed())
		PartyHost_StartDemo(&g_lobbyData, CONTROLLER_INDEX_0);
}

// 0090F410  demo/demo_party.cpp:140 (1405DE6B0)
void Demo_PartyStopDemo_f()
{
	if (Demo_PartyCommandAllowed())
		PartyHost_StopDemo(&g_lobbyData, CONTROLLER_INDEX_0);
}

// 00909DC0  demo/demo_common.cpp:417 (1405D5A90): back to a time, or to the key frame before now. Not in a clip's
// preview.
void Demo_Back_f()
{
	if (!Demo_IsPlaying() || clientUIActives[0].connectionState <= CA_LOGO)
		return;
	const int serverTime = Cmd_Argc() == 2 ? atoi(Cmd_Argv(1)) : -1;
	if (Demo_IsClipPreviewRunning())  // Demo_JumpBack, inlined
		return;
	const int keyFrame = Demo_GetKeyFrameForJumpBack(LOCAL_CLIENT_0, serverTime);
	if (keyFrame >= 0)
		Demo_ProcessKeyFrameJump(LOCAL_CLIENT_0, keyFrame);
}

// 009206F0  demo/demo_ui.cpp:953 (1405F6F10): the last marker has no way on from it, so its speed is the player's
const char *Demo_GetTimeScaleModeNameForDollyCamMarker(int marker)
{
	if (!Demo_IsPlaybackInited())
		return "";
	const demoPlayback *playback = demo.playback;
	const demoDollyCameraTimeScaleMode mode = marker == playback->dollyCamMarkerCount - 1
		? DEMO_DOLLYCAM_TIMESCALE_MODE_MANUAL
		: playback->dollyCamMarkers[marker].timeScaleMode;
	switch (mode)
	{
	case DEMO_DOLLYCAM_TIMESCALE_MODE_MANUAL:
		return UI_SafeTranslateString("MENU_DEMO_DOLLYCAM_SPEED_SETTING_MANUAL");
	case DEMO_DOLLYCAM_TIMESCALE_MODE_LINEAR:
		return UI_SafeTranslateString("MENU_DEMO_DOLLYCAM_SPEED_SETTING_LINEAR");
	case DEMO_DOLLYCAM_TIMESCALE_MODE_FIXED:
		return UI_SafeTranslateString("MENU_DEMO_DOLLYCAM_SPEED_SETTING_FIXED");
	}
	return "";
}
// 00910430  demo/demo_playback.cpp:891 (1405E0880)
bool Demo_IsPaused()
{
	return Demo_IsPlaying() && Dvar_GetBool(demo_pause) && !(demo.playback && demo.playback->overridePause);
}

// demo/demo_playback.cpp (inlined)
static bool Demo_IsCompleted()  // name made up: written out at each use
{
	return !demo.shutdownInProgress && demo.playback->completed;
}

// A clip is up, by itself or in a preview (inlined).
static bool Demo_IsAnyClipPlaying()  // name made up: Demo_IsClipPlaying() || Demo_IsClipPreviewRunning()
{
	return Demo_IsPlaying() && (demo.header.isDemoClip || (Demo_IsPlaybackInited() && demo.playback->clipState == 4));
}

// 0090ED00  demo/demo_contentserver.cpp:2311 (inlined)
static bool Demo_HaveWeDownloadedNextFileSegmentData()
{
	// DOWNLOAD_STREAMING_STATE_NONE, _FULL_FILE and _FINISHED
	return store_demoDownloadPhase == 0 || store_demoDownloadPhase == 1 || store_demoDownloadPhase == 5 ||
		store_demoFileReadOffset + 0x10000 <= store_demoDownloadWriter;
}

// 009189F0  demo/demo_playback.cpp:879 (1405E07E0)
bool Demo_IsTimeStopped()
{
	if (Demo_IsPaused())
		return true;
	if (!Demo_IsPlaybackInited())
		return false;
	if (Demo_IsCompleted() || (Demo_IsPlaying() && (demo.header.isDemoClip || demo.playback->clipState == 4) &&
								  demo.playback->clipPausedState))
		return true;
	return !demo.shutdownInProgress && demo.playback->waitingForDownloadData &&
		!Demo_HaveWeDownloadedNextFileSegmentData();
}

// 009065E0  demo/demo_camera.cpp:571 (1405CF110): a playing dolly camera's marker has a speed of its own
bool Demo_IsTimeScaleAdjustmentEnabled(LocalClientNum_t localClientNum)
{
	if (!Demo_IsPlaying() || !Demo_IsPlaybackInited() || demo.playback->cameraMode != 2 ||
		demo.playback->freeCameraMode != DEMO_FREECAM_MODE_DOLLY)
		return true;
	const demoPlayback *playback = demo.playback;
	if (playback->dollyCamMarkerCount <= 0)
		return true;
	int marker = 0;  // Demo_GetDollyCamMarkerForTime, inlined
	while (marker < playback->dollyCamMarkerCount && playback->dollyCamMarkers[marker].time < cgArray->time)
		++marker;
	--marker;
	return marker < 0 || !(Demo_GetInterpolatedTimeScaleForDollyCamMarker(localClientNum, marker) > 0.0f);
}

// 009177F0  demo/demo_playback.cpp:5201 (1405E7870)
bool Demo_CanStartClipRecord(LocalClientNum_t localClientNum)
{
	if (Demo_IsPlaybackInited() &&
		((demo.playback->clipState != 0 && demo.playback->clipState != 3) || Demo_IsCompleted()))  // idle, paused
		return false;
	if (Demo_IsAnyClipPlaying())
		return false;
	if (Demo_IsPlaying() && Demo_IsPlaybackInited() && demo.playback->cameraMode == 2 &&
		demo.playback->freeCameraMode == DEMO_FREECAM_MODE_EDIT)  // Demo_IsCameraEditMode, inlined
		return false;
	if (!demo.playback->mainClipRecordingBuf)
		return false;
	if (demo.playback->segmentCount == 20)
	{
		Demo_Error(localClientNum, "MENU_ERROR", "MENU_DEMO_MAX_SEGMENTS_REACHED");
		return false;
	}
	if (demo.playback->clipRecordBufIndex > 0xEFFFF)
	{
		Demo_Error(localClientNum, "MENU_ERROR", "MENU_DEMO_MAX_CLIP_FILESIZE_REACHED");
		return false;
	}
	return true;
}

// 00918A90  demo/demo_playback.cpp:1376 (1405E0D30)
void Demo_SwitchPlayer(LocalClientNum_t localClientNum, bool anticlockwise, int depth)
{
	if (Demo_IsPlaying() && Demo_IsPlaybackInited() && demo.playback->cameraMode == 2)
		return;
	if (Demo_IsPlaybackInited() && Demo_IsCompleted())
		return;
	if (Demo_IsAnyClipPlaying())
		return;
	const bool switched = Demo_SwitchPlayerInternal(localClientNum, anticlockwise, depth, false);
	if (Demo_IsPaused() && switched)
		Demo_UpdateCurrentSnapshot(localClientNum, &demo.snapshot.ps[Dvar_GetInt(demo_client)]);
}
#endif
