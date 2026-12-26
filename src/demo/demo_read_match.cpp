// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj)
#define T6_SOURCE "demo/demo_playback.cpp"
#ifdef T6_STORE
#include "client/client.h"
#include "demo/demo.h"

extern SnapshotInfo_s demo_defaultSnapInfo;  // demo_common.cpp
// The last isEntity argument is constant false and the Store callers leave it uninitialized, but the
// Store writer uses that stack slot for its last changed field (1403C14B7). Keep space for it.
int MSG_WriteDeltaStruct(SnapshotInfo_s *snapInfo, msg_t *msg, int time, const unsigned char *from,
                         const unsigned char *to, int force, int numFields, int indexBits, const NetField *stateFields,
                         int bChangeBit, int skippedFieldBits, bool isEntity)
#ifndef T6_REPLAY
	__asm__("?MSG_WriteDeltaStruct@@YAHPEAUSnapshotInfo_s@@PEAUmsg_t@@HPEBE2HHHPEBUNetField@@HH@Z")
#endif
	;

static_assert(__builtin_offsetof(clientActive_t, parseMatchStatesBuf) == 0, "clientActive_t.parseMatchStatesBuf");
static_assert(__builtin_offsetof(clientActive_t, numParseMatchStates) == 8, "clientActive_t.numParseMatchStates");
static_assert(__builtin_offsetof(clientActive_t, parseMatchStateIndex) == 0x2BD4, "clientActive_t.parseMatchStateIndex");

// 1405EAD30  demo/demo_playback.cpp:6595. The Store inlines MSG_ReadDeltaMatchState, MSG_WriteDeltaMatchState and
// Demo_AdjustTimeForMatchState. The delta baseline keeps the original timers. Only the parse ring sees clip time.
void Demo_ReadMatchState(LocalClientNum_t localClientNum, msg_t *msg, int time)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	MatchState *remoteTo = &cl->parseMatchStatesBuf[cl->parseMatchStateIndex % cl->numParseMatchStates];
	MatchState *from = &demo.snapshot.matchState;

	// MSG_ClearLastReferencedEntity and MSG_ReadEntityIndex(msg, 0)
	msg->lastEntityRef = -1;
	if (MSG_ReadBit(msg))
		++msg->lastEntityRef;
	else
		msg->lastEntityRef = MSG_ReadBits(msg, 0);

	const NetField *fields = MSG_GetNetFieldList(NET_FIELD_TYPE_MATCHSTATE, demo.state == DEMO_STATE_PLAYING)->array;
	const int count = (int)MSG_GetNetFieldList(NET_FIELD_TYPE_MATCHSTATE, demo.state == DEMO_STATE_PLAYING)->count;
	// A removal bit leaves the previous occupant of this slot in place. It is still copied and committed (B0801).
	if (MSG_ReadBit(msg) != 1)
	{
		remoteTo->index = 0;
		MSG_ReadDeltaFields(msg, time, from, remoteTo, count, fields, 1);
	}

	if (demo.playbackInited && demo.playback->clipState == DEMO_CLIP_RECORD_CONTINUOUS)
	{
		msg_t *clip = &demo.playback->clipRecordingMsg;
		clip->lastEntityRef = -1;
		const NetField *clipFields = MSG_GetNetFieldList(NET_FIELD_TYPE_MATCHSTATE, demo_defaultSnapInfo.demoSnapshot)->array;
		const int clipCount = (int)MSG_GetNetFieldList(NET_FIELD_TYPE_MATCHSTATE, demo_defaultSnapInfo.demoSnapshot)->count;
		MSG_WriteDeltaStruct(&demo_defaultSnapInfo, clip, time, (const unsigned char *)from,
		                     (const unsigned char *)remoteTo, 1, clipCount, 0, clipFields, 0, 1, false);
	}

	*from = *remoteTo;
	if (demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip)
	{
		// The server asserts nonnegative results at lines 3966 and 3975. The Store keeps negative timers (B0802).
		for (int &timer : remoteTo->archivedState.bombTimer)
		{
			if (timer)
				timer = (int)((unsigned int)timer - time + demo.playback->clipServerTime);
		}
	}
	++cl->parseMatchStateIndex;
}
#endif
