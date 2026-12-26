// Use the game's player delta writer to make films and the same reader and writer for both replays.
#include <stdlib.h>
#include <string.h>

#include "client/client.h"
#include "demo/demo.h"
#include "demo/demo_bits.h"
#include "universal/dvar.h"

#define MS __attribute__((ms_abi))
demoMain demo;
const dvar_t *demo_client;
SnapshotInfo_s demo_defaultSnapInfo;

namespace
{
unsigned char *image;
const unsigned int *rvas;
clientActive_t client;
demoPlayback playback;
dvar_t selected;
unsigned char data[65536];

struct Result
{
	playerState_s ps[18];
	playerState_s returned;
	playerState_s recorded;
	msg_t input;
	msg_t clip;
	unsigned char bytes[4096];
};
Result original, reconstructed;
}

extern "C" MS void *PlayerCopy(void *dest, const void *src, size_t size) { return memcpy(dest, src, size); }
extern "C" MS void *PlayerSet(void *dest, int value, size_t size) { return memset(dest, value, size); }
extern "C" MS int PlayerCompare(const void *a, const void *b, size_t size) { return memcmp(a, b, size); }
extern "C" MS int PlayerAtoi(const char *s) { return atoi(s); }

int Dvar_GetInt(const dvar_t *dvar)
{
	using Get = int (MS *)(const dvar_t *);
	return ((Get)(image + rvas[9]))(dvar);
}

int MSG_ReadBit(msg_t *msg)
{
	using Read = int (MS *)(msg_t *);
	return ((Read)(image + rvas[6]))(msg);
}

void MSG_ReadDeltaPlayerstate(LocalClientNum_t lc, msg_t *msg, int time, const playerState_s *from,
                              playerState_s *to, bool ignore, ClientNum_t number)
{
	using Read = void (MS *)(LocalClientNum_t, msg_t *, int, const playerState_s *, playerState_s *, bool, ClientNum_t);
	((Read)(image + rvas[7]))(lc, msg, time, from, to, ignore, number);
}

void MSG_WriteDeltaPlayerstate(SnapshotInfo_s *info, msg_t *msg, int time, const playerState_s *from,
                               const playerState_s *to)
{
	using Write = void (MS *)(SnapshotInfo_s *, msg_t *, int, const playerState_s *, const playerState_s *);
	((Write)(image + rvas[8]))(info, msg, time, from, to);
}

static int Run(bool useOriginal, int flags, int count, int mask, int number, int time, int clipTime, Result &out)
{
	memset(&out, 0, sizeof(out));
	demoMain *mapped = (demoMain *)(image + rvas[1]);
	demo.state = (flags & 1) ? DEMO_STATE_PLAYING : DEMO_STATE_RECORDING;
	demo.header.version = 13;
	demo.header.maxClients = count;
	demo.header.isDemoClip = flags & 2;
	demo.playbackInited = flags & 4;
	demo.playback = &playback;
	playback.clipServerTime = clipTime;
	playback.clipState = (flags & 8) ? DEMO_CLIP_RECORD_CONTINUOUS : DEMO_CLIP_IDLE;
	playback.clipRecordPS = {};
	playback.clipRecordPS.vehicleState.entity = 0x3FF;
	playback.clipRecordingMsg = {};
	playback.clipRecordingMsg.data = out.bytes;
	playback.clipRecordingMsg.maxsize = (flags & 16) ? 0 : sizeof(out.bytes);
	if (flags & 32)
	{
		out.bytes[0] = 3;
		playback.clipRecordingMsg.cursize = 1;
		playback.clipRecordingMsg.bit = 2;
	}
	demo_defaultSnapInfo = {};
	demo_defaultSnapInfo.demoSnapshot = true;
	mapped->state = demo.state;
	mapped->header = demo.header;
	mapped->playbackInited = demo.playbackInited;
	mapped->playback = &playback;
	*(SnapshotInfo_s *)(image + rvas[2]) = demo_defaultSnapInfo;
	*(const dvar_t **)(image + rvas[3]) = demo_client;
	*(clientActive_t **)(image + rvas[4]) = &client;
	*(int *)(image + rvas[5]) = 1;

	msg_t &msg = out.input;
	msg.data = data;
	msg.maxsize = sizeof(data);
	for (int i = 0; i < 18; ++i)
	{
		playerState_s &ps = demo.snapshot.ps[i];
		ps = {};
		ps.clientNum = i;
		ps.commandTime = 100 + i;
		ps.stats[0] = 13 + i;
		ps.vehicleState.entity = 0x3FF;
		ps.shellshockTime = 990;
		ps.shellshockDuration = 200;
		ps.hud.archival[0].type = 9;
		ps.hud.archival[0].time = 1200 + i;
		mapped->snapshot.ps[i] = ps;
		if (i >= count)
			continue;
		MSG_WriteBitInline(&msg, (mask >> i) & 1);
		if ((mask >> i) & 1)
		{
			playerState_s next = ps;
			next.commandTime = 850 + i;
			next.stats[0] = 44 + i;
			MSG_WriteDeltaPlayerstate(&demo_defaultSnapInfo, &msg, time, &ps, &next);
		}
	}
	msg.readOnly = 1;
	msg.bit = 0;
	if (useOriginal)
	{
		using Read = playerState_s (MS *)(LocalClientNum_t, msg_t *, int);
		out.returned = ((Read)(image + rvas[0]))(LOCAL_CLIENT_0, &msg, time);
	}
	else
		out.returned = Demo_ReadPlayerStates(LOCAL_CLIENT_0, &msg, time);
	memcpy(out.ps, (useOriginal ? mapped : &demo)->snapshot.ps, sizeof(out.ps));
	out.recorded = playback.clipRecordPS;
	out.clip = playback.clipRecordingMsg;
	out.clip.data = out.input.data = nullptr;
	if (msg.overflowed || msg.readcount != msg.cursize)
		return -1;
	for (int i = 0; i < count; ++i)
	{
		bool updated = (mask >> i) & 1;
		if (out.ps[i].stats[0] != (updated ? 44 : 13) + i)
			return -2;
		if (out.ps[i].commandTime != (updated ? ((flags & 3) == 3 ? clipTime : time) : 100 + i))
			return -3;
	}
	const playerState_s &followed = out.ps[number];
	if (out.returned.clientNum != number || out.returned.commandTime != followed.commandTime)
		return -4;
	if ((flags & 12) == 12 && memcmp(&out.recorded, &followed, sizeof(followed)))
		return -5;
	if (followed.hud.archival[0].time != 1200 + number)
		return -6;
	int clock = 1200 + number;
	if ((flags & 3) == 3)
		clock = clock > time ? clock - time + clipTime : 0;
	if (out.returned.hud.archival[0].time != clock)
		return -7;
	return 0;
}

extern "C" int CheckPlayers(unsigned char *base, const unsigned int *addresses, int flags, int count, int mask,
                            int type, int number, int time, int clipTime)
{
	image = base;
	rvas = addresses;
	demo_client = type ? &selected : nullptr;
	selected.type = (dvarType_t)type;
	selected.current.integer = number;
	if (type == DVAR_TYPE_FLOAT)
		selected.current.value = number + 0.5f;
	if (type == DVAR_TYPE_STRING)
		selected.current.string = "  +2demo";
	int result = Run(true, flags, count, mask, number, time, clipTime, original);
	if (result)
		return result;
	result = Run(false, flags, count, mask, number, time, clipTime, reconstructed);
	if (result)
		return result;
	const unsigned char *a = (const unsigned char *)&original;
	const unsigned char *b = (const unsigned char *)&reconstructed;
	if (memcmp(a, b, sizeof(Result)))
	{
		for (unsigned int i = 0; i < sizeof(Result); ++i)
		{
			if (a[i] != b[i])
				return i + 1;
		}
	}
	return 0;
}
