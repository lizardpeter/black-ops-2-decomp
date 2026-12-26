// Keep the exe's MSG code and its versioned field lists on both sides of the comparison.
#include <string.h>

#include "client/client.h"
#include "demo/demo.h"

demoMain demo;
SnapshotInfo_s demo_defaultSnapInfo;
clientActive_t *clients;
int cl_maxLocalClients;

static unsigned char *image;
static clientActive_t client;
static demoPlayback playback;
static const unsigned int *rvas;

int MSG_ReadBit(msg_t *msg)
{
	using Read = int (__attribute__((ms_abi)) *)(msg_t *);
	return ((Read)(image + rvas[5]))(msg);
}

int MSG_ReadBits(msg_t *msg, int bits)
{
	using Read = int (__attribute__((ms_abi)) *)(msg_t *, int);
	return ((Read)(image + rvas[6]))(msg, bits);
}

const NetFieldList *MSG_GetNetFieldList(netFieldTypes_t type, bool playing)
{
	using Get = const NetFieldList *(__attribute__((ms_abi)) *)(netFieldTypes_t, bool);
	return ((Get)(image + rvas[7]))(type, playing);
}

void MSG_ReadDeltaFields(msg_t *msg, int time, const void *from, void *to, int count, const NetField *fields, int skip)
{
	// In the Store reader the server's trailing isEntity argument is scratch (MP 1403AE096).
	using Read = void (__attribute__((ms_abi)) *)(msg_t *, int, const void *, void *, int, const NetField *, int, bool);
	((Read)(image + rvas[8]))(msg, time, from, to, count, fields, skip, false);
}

int MSG_WriteDeltaStruct(SnapshotInfo_s *info, msg_t *msg, int time, const unsigned char *from, const unsigned char *to,
                         int force, int count, int bits, const NetField *fields, int change, int skip, bool entity)
{
	using Write = int (__attribute__((ms_abi)) *)(SnapshotInfo_s *, msg_t *, int, const unsigned char *,
	                                            const unsigned char *, int, int, int, const NetField *, int, int, bool);
	return ((Write)(image + rvas[9]))(info, msg, time, from, to, force, count, bits, fields, change, skip, entity);
}

struct Result
{
	MatchState match;
	MatchState ring[3];
	int index;
	msg_t input;
	msg_t clip;
	unsigned char buffer[512];
};

extern "C" unsigned int MatchSize()
{
	return sizeof(Result);
}

extern "C" int MatchRun(unsigned char *base, const unsigned int *addresses, bool original, int flags, int index,
                       int packet, int version, int time, int clipTime, Result *out)
{
	unsigned char data[512] = {};
	image = base;
	rvas = addresses;
	memset(out, 0, sizeof(*out));
	clients = &client;
	cl_maxLocalClients = 1;
	*(clientActive_t **)(base + rvas[3]) = clients;
	*(int *)(base + rvas[4]) = cl_maxLocalClients;
	client.parseMatchStatesBuf = out->ring;
	client.numParseMatchStates = 3;
	client.parseMatchStateIndex = index;
	for (int i = 0; i < 3; ++i)
	{
		out->ring[i].archivedState.bombTimer[0] = 100 + i;
		memset(out->ring[i].unknown34, 7 + i, sizeof(out->ring[i].unknown34));
	}
	demo.state = (flags & 1) ? DEMO_STATE_PLAYING : DEMO_STATE_RECORDING;
	demo.header.isDemoClip = flags & 2;
	demo.header.version = version;
	demo.playback = &playback;
	demo.playbackInited = flags & 4;
	playback.clipState = (flags & 8) ? DEMO_CLIP_RECORD_CONTINUOUS : DEMO_CLIP_IDLE;
	playback.clipServerTime = clipTime;
	playback.clipRecordingMsg = {};
	playback.clipRecordingMsg.data = out->buffer;
	playback.clipRecordingMsg.maxsize = (flags & 16) ? 0 : sizeof(out->buffer);
	playback.clipRecordingMsg.lastEntityRef = 4;
	demo_defaultSnapInfo.demoSnapshot = flags & 32;
	*(SnapshotInfo_s *)(base + rvas[2]) = demo_defaultSnapInfo;
	MatchState &from = demo.snapshot.matchState;
	from = {};
	from.archivedState.matchUIVisibilityFlags = 7;
	from.archivedState.bombTimer[0] = 0;
	from.archivedState.bombTimer[1] = 1200;
	// The version and state are also used by MSG_GetNetFieldList when the reconstruction runs.
	demoMain *mapped = (demoMain *)(base + rvas[1]);
	mapped->state = demo.state;
	mapped->header = demo.header;
	mapped->playback = &playback;
	mapped->playbackInited = demo.playbackInited;
	mapped->snapshot.matchState = from;

	msg_t &msg = out->input;
	msg.data = data;
	msg.maxsize = sizeof(data);
	msg.lastEntityRef = -1;
	if (packet == 4)
	{
		MatchState next = from;
		next.archivedState.matchUIVisibilityFlags = 3;
		next.archivedState.bombTimer[0] = 740;
		const NetFieldList *list = MSG_GetNetFieldList(NET_FIELD_TYPE_MATCHSTATE, demo.state == DEMO_STATE_PLAYING);
		MSG_WriteDeltaStruct(&demo_defaultSnapInfo, &msg, time, (const unsigned char *)&from,
		                     (const unsigned char *)&next, 1, list->count, 0, list->array, 0, 1, false);
		msg.bit = 0;
	}
	else
	{
		data[0] = (unsigned char)packet;  // index bit, removal bit, no changed fields
		msg.cursize = 1;
	}
	msg.lastEntityRef = 42;
	msg.readOnly = 1;
	if (original)
	{
		using Read = void (__attribute__((ms_abi)) *)(LocalClientNum_t, msg_t *, int);
		((Read)(base + rvas[0]))(LOCAL_CLIENT_0, &msg, time);
	}
	else
		Demo_ReadMatchState(LOCAL_CLIENT_0, &msg, time);

	out->match = original ? mapped->snapshot.matchState : demo.snapshot.matchState;
	out->index = client.parseMatchStateIndex;
	out->clip = playback.clipRecordingMsg;
	out->input.data = out->clip.data = nullptr;
	return out->ring[index % 3].archivedState.bombTimer[0];
}
