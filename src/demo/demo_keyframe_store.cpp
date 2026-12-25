// demo/demo_playback.cpp and demo_recording.cpp (CoDMPServer_PC: demo_playback.obj, demo_recording.obj), the Store
// build's functions: a film's key frames, its header and what changes when another player is watched.
#ifdef T6_STORE
#define T6_SOURCE "demo/demo_playback.cpp"

#include <string.h>

#include "cgame_mp/cg_local_mp.h"
#include "client/client.h"
#include "demo/demo.h"
#include "live/live_stats_store.h"
#include "qcommon/msg_write_store.h"
#include "t6_static.h"

extern const dvar_t *demo_keyframerate;
extern const dvar_t *demo_client;
void EndShellShock(LocalClientNum_t localClientNum);
void CG_ResetLowHealthOverlay(cg_t *cgameGlob);
void CG_MenuShowNotify(LocalClientNum_t localClientNum, int menuToShow);
void MSG_WriteBit(msg_t *msg, bool value);
void MSG_Embed(msg_t *msg, const msg_t *embedded);
void Com_GametypeSettings_Write(msg_t *msg);
void Demo_WriteClipCommandsInternal(LocalClientNum_t localClientNum, msg_t *msg, bool compressed);
void Demo_GenerateUncompressedSnapshot(LocalClientNum_t localClientNum, msg_t *msg, demoSnapshotData *snapshot,
	bool isKeyframe);
bool Demo_IsEnabled();

// 009106E0  demo/demo_playback.cpp:1224 (1405E09F0): the last player's screen effects stop
void Demo_SetupForPlayerSwitch(LocalClientNum_t localClientNum)
{
	cg_t *cgameGlob = cgArray;
	EndShellShock(localClientNum);
	cgameGlob->v_dmg_time = 1;
	CG_ResetLowHealthOverlay(cgameGlob);
	refdef_t &refdef = cgameGlob->refdef;
	refdef.poisonCurAmountTarget = 0.0f;
	refdef.poisonCurAmount = 0.0f;
	refdef.waterSheetingFx.enabled = false;
	refdef.waterSheetingFx.duration = 0;
	refdef.electrifiedFx.enabled = false;
	refdef.electrifiedFx.duration = 0;
	refdef.flameFx.enabled = false;
	refdef.flameFx.duration = 0;
	if (demo.playbackInited)
		demo.playback->switchedPlayers = true;
}

// demo/demo_playback.cpp (1405CF1A0): a dolly camera's time scale between this marker and the next, -1 for the last one
float Demo_GetInterpolatedTimeScaleForDollyCamMarker(LocalClientNum_t localClientNum, int marker)
{
	if (!demo.playbackInited)
		return -1.0f;
	const demoPlayback *playback = demo.playback;
	if (playback->dollyCamMarkerCount <= 0 || marker == playback->dollyCamMarkerCount - 1)
		return -1.0f;
	const demoDollyCameraMarker &from = playback->dollyCamMarkers[marker];
	const demoDollyCameraMarker &to = playback->dollyCamMarkers[marker + 1];
	switch (from.timeScaleMode)
	{
	case DEMO_DOLLYCAM_TIMESCALE_MODE_MANUAL:
		return -1.0f;
	case DEMO_DOLLYCAM_TIMESCALE_MODE_LINEAR:
		return (float)(cgArray->time - from.time) / (float)(to.time - from.time) *
			(to.timeScaleValue - from.timeScaleValue) + from.timeScaleValue;
	case DEMO_DOLLYCAM_TIMESCALE_MODE_FIXED:
		return from.timeScaleValue;
	default:
		return 1.0f;
	}
}

// 00911140  demo/demo_playback.cpp:2812 (1405E24D0): the clip's players are its segments', each once
void Demo_PopulateClipPlayerTags()
{
	demoTaggedPlayers &tagged = demo.playback->clipTaggedPlayers;
	memset(&tagged, 0, sizeof(tagged));
	for (int segmentIndex = 0; segmentIndex < demo.playback->segmentCount; ++segmentIndex)
	{
		const demoTaggedPlayers &players = demo.playback->segments[segmentIndex].taggedPlayers;
		for (int i = 0; i < players.count; ++i)
		{
			const int playerIndex = players.playerIndex[i];
			bool found = false;
			for (int k = 0; k < tagged.count && !found; ++k)
				found = tagged.playerIndex[k] == playerIndex;
			if (!found && playerIndex >= 0)
				tagged.playerIndex[tagged.count++] = playerIndex;
		}
	}
}

// 00912400  demo/demo_playback.cpp:3665 (1405E4730)
bool Demo_ShouldGenerateKeyFrameSnapshot(LocalClientNum_t localClientNum, int time)
{
	if (!Demo_IsEnabled() || !demo.playbackInited || !demo.playback->keyframeBuf || !cgArray || !cgArray->nextSnap)
		return false;
	if (demo.state == DEMO_STATE_PLAYING && (demo.playbackMode & 1))
		return demo.lastProcessedTime == -1;
	if (demo.lastProcessedTime == -1 || demo.playback->forceKeyframe)
		return true;
	return (time - demo.lastProcessedTime) / 1000 >= Store_DvarGetInt(demo_keyframerate);
}

// 00918B90  demo/demo_playback.cpp:3705 (1405E4830)
void Demo_GenerateKeyFrameSnapshot(LocalClientNum_t localClientNum, demoSnapshotData *snapshot)
{
	msg_t msg;
	MSG_Init(&msg, demo.msgBuf1, sizeof(demo.msgBuf1));
	if (demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip)
	{
		demo.playback->forceWriteClipCommands = true;
		Demo_WriteClipCommandsInternal(localClientNum, &msg, false);
	}
	Demo_GenerateUncompressedSnapshot(localClientNum, &msg, &demo.snapshot, true);
	MSG_Init(&demo.playback->keyframeMsg, demo.memBlock.compressedMsgBuf, sizeof(demo.memBlock.compressedMsgBuf));
	MSG_Embed(&demo.playback->keyframeMsg, &msg);
	demo.playback->keyframeGenerated = true;
	demo.playback->forceKeyframe = false;
}

// A trajectory that starts or ends elsewhere in time: one that is over by then ends as far before the new time as it
// was through.
static inline void Demo_AdjustTimeForTrajectory(int time, int clipServerTime, int &trTime, int trDuration)
{
	if (!trTime)
		return;
	const int newTime = trTime - time + clipServerTime;
	if (newTime > 0)
	{
		trTime = newTime;
		return;
	}
	const int left = trDuration - time + trTime;
	if (left < 0)
	{
		trTime = 0;
		return;
	}
	const int passed = time - trTime;
	trTime = clipServerTime - (int)((float)passed / (float)(left + passed) * (float)trDuration);
}

static inline int Demo_AdjustTime(int time, int clipServerTime, int eventTime)  // name made up: written out at each use
{
	const int newTime = eventTime - time + clipServerTime;
	return newTime > 0 ? newTime : 0;
}

// 00913270  demo/demo_playback.cpp:4530 (1405E5220): an entity's times in the film become the clip's
void Demo_AdjustTimeForEntityState(int time, int clipServerTime, entityState_s *es)
{
	if (es->time2)
		es->time2 = Demo_AdjustTime(time, clipServerTime, es->time2);
	Demo_AdjustTimeForTrajectory(time, clipServerTime, es->lerp.pos.trTime, es->lerp.pos.trDuration);
	Demo_AdjustTimeForTrajectory(time, clipServerTime, es->lerp.apos.trTime, es->lerp.apos.trDuration);
	if (es->eType != ET_GENERAL && es->eType != ET_MISSILE)
		return;
	if (es->eType == ET_MISSILE && es->lerp.u.missile.fuseTime)
		es->lerp.u.missile.fuseTime = Demo_AdjustTime(time, clipServerTime, es->lerp.u.missile.fuseTime);
	if (es->lerp.u.missile.launchTime)  // a general entity's first word is a time too
		es->lerp.u.missile.launchTime = Demo_AdjustTime(time, clipServerTime, es->lerp.u.missile.launchTime);
}

// 0091CCF0  demo/demo_recording.cpp:703 (1405F19B0)
void Demo_WriteHeader(msg_t *msg, bool isDemoClip)
{
	MSG_WriteByte(msg, demo.header.version);
	MSG_WriteByte(msg, demo.header.maxClients);
	MSG_WriteLong(msg, demo.header.defaultClient);
	MSG_WriteBit(msg, isDemoClip);
	MSG_WriteBit(msg, demo.header.hasExtraNetworkProfileData);
	MSG_WriteBit(msg, demo.header.isZombie);
	MSG_WriteBit(msg, demo.header.settings.onlinegame);
	MSG_WriteBit(msg, demo.header.settings.xblive_privatematch);
	MSG_WriteBit(msg, demo.header.settings.xblive_wagermatch);
	MSG_WriteBit(msg, demo.header.settings.systemlink);
	MSG_WriteBit(msg, demo.header.settings.isClientConsole);
	MSG_WriteBit(msg, demo.header.settings.isDedicatedServer);
	Com_GametypeSettings_Write(msg);
}
#endif
