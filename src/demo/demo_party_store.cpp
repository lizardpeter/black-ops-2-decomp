// demo/demo_party.cpp, demo_common.cpp, demo_playback.cpp and demo_ui.cpp (CoDMPServer_PC: demo_*.obj), the Store
// build's functions: console commands of the theater lobby and small questions.
#ifdef T6_STORE
#define T6_SOURCE "demo/demo_party.cpp"

#include <stdlib.h>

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
#endif
