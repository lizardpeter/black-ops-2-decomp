// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj)
#ifdef T6_STORE
#include "t6_static.h"
#include "demo/demo.h"
#include "client/client.h"
#include "universal/dvar.h"

extern const dvar_t *demo_client;
bool Demo_IsPaused();
#define T6_SOURCE "qcommon/common.cpp"
T6_STATIC float com_codeTimeScale T6_AT("", "com_codeTimeScale");
#undef T6_SOURCE

// 0091FD40  demo/demo_ui.cpp:493, inlined in both directions. Keep the caller's -1s if no interval matches.
static void Demo_GetConnectionTimeInfoForPlayer(LocalClientNum_t localClientNum, int *connectTime, int *disconnectTime)
{
	const int clientNum = Dvar_GetInt(demo_client);
	const int time = CL_GetLocalClientGlobals(localClientNum)->snap.serverTime;
	for (int i = 0; i < demo.footer.numConnectedPlayers; ++i)  // B0168
	{
		const demoConnectedPlayers &player = demo.footer.connectedPlayers[i];
		if (player.clientNum == clientNum && player.connectTime <= time && time <= player.disconnectTime)
		{
			*connectTime = player.connectTime;
			*disconnectTime = player.disconnectTime;
			return;
		}
	}
}

// 00915FD0  demo/demo_playback.cpp:1647 (Store MP 1405E0F10, ZM 1405E0670).
int Demo_GetKeyFrameForJumpBack(LocalClientNum_t localClientNum, int newServerTime)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const int current = demo.playback->keyframeIndex;
	int connectTime = -1, disconnectTime = -1;
	bool checkForFirstKeyframe = false;
	const bool checkForPlayerConnectTime = !(Demo_IsPlaying() && demo.header.isDemoClip);
	if (checkForPlayerConnectTime)
	{
		Demo_GetConnectionTimeInfoForPlayer(localClientNum, &connectTime, &disconnectTime);
		const int step = !Demo_IsPaused() && com_codeTimeScale > 2.0f ? 2400 : 800;
		if (newServerTime < 0)
			newServerTime = static_cast<int>(static_cast<unsigned int>(cl->snap.serverTime) - step);
		else if (newServerTime <= connectTime)
		{
			Demo_SwitchPlayerInternal(localClientNum, false, demo.header.defaultClient, true);
			checkForFirstKeyframe = newServerTime == 0;
		}
	}
	else if (newServerTime < 0)
	{
		const int clipTime = demo.playbackInited ? demo.playback->clipTime : 0;
		newServerTime = static_cast<int>(static_cast<unsigned int>(clipTime) - 800);
	}
	else
		checkForFirstKeyframe = newServerTime == 0;

	const demoKeyFrame *frames = demo.playback->keyFrame;
	if (frames[current].keyframeSnapshotTime <= newServerTime)
	{
		if (checkForPlayerConnectTime && frames[current].keyframeSnapshotTime <= connectTime)
			return -1;
		return current;
	}
	if (checkForFirstKeyframe)
	{
		int first = -1;
		for (int i = 0; i < 250; ++i)
		{
			const int time = frames[i].keyframeSnapshotTime;
			if (time >= 0 && (first < 0 || time < frames[first].keyframeSnapshotTime))
				first = i;
		}
		return first;
	}

	const int clientNum = Dvar_GetInt(demo_client);
	int index = current;
	// B0831: the counter starts at -1, so the search can try the preceding entry twice.
	for (int attempt = -1; attempt < 250; ++attempt)
	{
		index = index ? (index - 1) % 250 : 249;
		const int time = frames[index].keyframeSnapshotTime;
		if (time < 0 || time / 1000 >= newServerTime / 1000)
			continue;
		if (time >= frames[current].keyframeSnapshotTime && frames[current].keyframeSnapshotTime > 0)
			continue;
		if (checkForPlayerConnectTime && (index != 0 || clientNum != demo.header.defaultClient) &&
		    time / 1000 < connectTime / 1000)
			continue;
		return index;
	}
	return -1;
}

// 00916340  demo/demo_playback.cpp:1801 (Store MP 1405E1280, ZM 1405E09E0).
int Demo_GetKeyFrameForJumpForward(LocalClientNum_t localClientNum, int currentTime)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const int current = demo.playback->keyframeIndex;
	int connectTime = -1, disconnectTime = -1;
	const bool checkForPlayerConnectTime = !(Demo_IsPlaying() && demo.header.isDemoClip);
	if (checkForPlayerConnectTime)
	{
		Demo_GetConnectionTimeInfoForPlayer(localClientNum, &connectTime, &disconnectTime);
		// B0832: a missing connection leaves the -1 cutoff in force after switching players.
		if (currentTime < 0)
			currentTime = cl->snap.serverTime;
		else if (currentTime >= disconnectTime)
			Demo_SwitchPlayerInternal(localClientNum, false, demo.header.defaultClient, true);
	}
	else if (currentTime < 0)
		currentTime = demo.playbackInited ? demo.playback->clipTime : 0;

	if (demo.playback->keyFrame[current].keyframeSnapshotTime < currentTime)
		return -1;
	if (Demo_IsPaused())
		currentTime = static_cast<int>(static_cast<unsigned int>(currentTime) + 700);

	int bestTime = -1;
	int index = -1;
	for (int i = 0; i < 250; ++i)
	{
		const int time = demo.playback->keyFrame[i].keyframeSnapshotTime;
		if (time < 0 || time <= currentTime || (checkForPlayerConnectTime && time >= disconnectTime))
			continue;
		if (bestTime < 0 || time < bestTime)
		{
			bestTime = time;
			index = i;
		}
	}
	return index;
}
#endif
