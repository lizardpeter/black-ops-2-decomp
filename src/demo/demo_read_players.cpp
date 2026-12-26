// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj)
#define T6_SOURCE "demo/demo_playback.cpp"
#ifdef T6_STORE
#include "demo/demo.h"
#include "demo/demo_bits.h"
#include "universal/dvar.h"

extern SnapshotInfo_s demo_defaultSnapInfo;
extern const dvar_t *demo_client;
void MSG_WriteDeltaPlayerstate(SnapshotInfo_s *snapInfo, msg_t *msg, int time, const playerState_s *from,
                               const playerState_s *to);
void Demo_AdjustTimeForPlayerState(int time, int clipServerTime, playerState_s *ps);

// 1405EAF60  demo/demo_playback.cpp:6642. Update all players in the snapshot, record just the current player's
// delta (even when that player's input bit was clear), and adjust clip time on the returned copy only.
playerState_s Demo_ReadPlayerStates(LocalClientNum_t localClientNum, msg_t *msg, int time)
{
	const int client = Dvar_GetInt(demo_client);
	// As in the film header reader, maxClients is taken as-is (records/bugs.tsv B0169).
	for (int i = 0; i < demo.header.maxClients; ++i)
	{
		playerState_s *state = &demo.snapshot.ps[i];
		if (MSG_ReadBit(msg))
		{
			playerState_s ps;
			MSG_ReadDeltaPlayerstate(localClientNum, msg, time, state, &ps, false, (ClientNum_t)i);
			ps.commandTime = demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip
			                     ? demo.playback->clipServerTime
			                     : time;
			*state = ps;
		}
		if (demo.playbackInited && demo.playback->clipState == DEMO_CLIP_RECORD_CONTINUOUS)
		{
			MSG_WriteBitInline(&demo.playback->clipRecordingMsg, i == client);
			if (i == client)
			{
				MSG_WriteDeltaPlayerstate(&demo_defaultSnapInfo, &demo.playback->clipRecordingMsg, time,
				                          &demo.playback->clipRecordPS, state);
				demo.playback->clipRecordPS = *state;
			}
		}
	}

	playerState_s ps = demo.snapshot.ps[client];
	if (demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip)
		Demo_AdjustTimeForPlayerState(time, demo.playback->clipServerTime, &ps);
	return ps;
}
#endif
