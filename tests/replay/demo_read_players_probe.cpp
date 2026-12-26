// Use the game's player delta writer to make films and the same reader and writer for both replays.
#include <stdlib.h>
#include <string.h>

#include "client/client.h"
#include "demo/demo.h"
#include "demo/demo_bits.h"
#include "server/server.h"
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

template<class T>
int FirstDifference(const T &lhs, const T &rhs)
{
	if (!memcmp(&lhs, &rhs, sizeof(T)))
		return 0;
	const unsigned char *a = (const unsigned char *)&lhs;
	const unsigned char *b = (const unsigned char *)&rhs;
	for (unsigned int i = 0; i < sizeof(T); ++i)
	{
		if (a[i] != b[i])
			return i + 1;
	}
	return -1;
}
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

static playerState_s ReadPlayers(bool useOriginal, msg_t *msg, int time)
{
	if (useOriginal)
	{
		using Read = playerState_s (MS *)(LocalClientNum_t, msg_t *, int);
		return ((Read)(image + rvas[0]))(LOCAL_CLIENT_0, msg, time);
	}
	return Demo_ReadPlayerStates(LOCAL_CLIENT_0, msg, time);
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
	out.returned = ReadPlayers(useOriginal, &msg, time);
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
	return FirstDifference(original, reconstructed);
}

// The recording path uses the same MSG_WriteDeltaPlayerstate and now tests the state selection as well.
serverStatic_t svs;
serverStaticHeader_t svsHeader;
level_locals_t level;
playerState_s demo_defaultPlayerState;

void Demo_WritePlayerStates(msg_t *msg, bool liveStreamNoDelta);

namespace
{
client_t connections[18];
gclient_t players[18];
gentity_t entities[18];

struct Recording
{
	playerState_s baseline[18];
	msg_t msg;
	unsigned char bytes[65536];
};
Recording game, rebuilt;
playerState_s previous[18];

void Record(bool useOriginal, const unsigned int *writer, int flags, int count, int active, int session, int pm,
            Recording &out)
{
	memset(&out, 0, sizeof(out));
	msg_t &msg = out.msg;
	msg.data = out.bytes;
	msg.maxsize = (flags & 8) ? 0 : sizeof(out.bytes);
	if (flags & 16)
	{
		out.bytes[0] = 0x21;
		msg.cursize = 1;
		msg.bit = 7;
	}

	svsHeader.time = 12000;
	svs.clients = connections;
	level.clients = players;
	demo_defaultPlayerState.vehicleState.entity = 0x3FF;
	demo_defaultPlayerState.stats[0] = 8;
	demo_defaultSnapInfo = {};
	demo_defaultSnapInfo.clientNum = INVALID_CLIENT_INDEX;
	demo_defaultSnapInfo.snapshotDeltaTime = svsHeader.time;
	demo_defaultSnapInfo.demoSnapshot = true;
	demo.header.version = 13;
	demo.header.maxClients = count;
	demo.state = DEMO_STATE_RECORDING;
	demo.intermissionPointOrigin.x = 104.0f;
	demo.intermissionPointOrigin.y = 234.0f;
	demo.intermissionPointOrigin.z = 20.0f;
	demo.intermissionPointAngles.y = 90.0f;
	for (int i = 0; i < 18; ++i)
	{
		connections[i].header.state = ((active >> i) & 1) ? 5 : 3;
		connections[i].gentity = &entities[i];
		entities[i].client = &players[i];
		players[i].archiveTime = (flags & 2) ? 350 : 0;
		players[i].forceSpectatorClient = (flags & 32) ? (i == count - 1 ? -1 : 0) : ((flags & 1) ? 0 : -1);
		playerState_s &ps = players[i].ps;
		ps = demo_defaultPlayerState;
		ps.commandTime = 11000 + i;
		ps.stats[0] = 100 + i;
		ps.clientNum = i;
		ps.hud.current[0].type = 9;
		ps.hud.current[0].time = 13000 + i;
		demo.playerSessionState[i] = (session + i) % 4;
		playerState_s &prev = demo.snapshot.ps[i];
		prev = ps;
		prev.pm_type = pm;
		prev.commandTime -= 42;
		prev.stats[0] = 20 + i;
		prev.hud.current[0].time -= 80;
		prev.hud.archival[0] = prev.hud.current[0];
		previous[i] = prev;
	}

	demoMain *mapped = (demoMain *)(image + rvas[1]);
	mapped->state = demo.state;
	mapped->header = demo.header;
	mapped->intermissionPointOrigin = demo.intermissionPointOrigin;
	mapped->intermissionPointAngles = demo.intermissionPointAngles;
	memcpy(mapped->playerSessionState, demo.playerSessionState, sizeof(demo.playerSessionState));
	memcpy(mapped->snapshot.ps, demo.snapshot.ps, sizeof(demo.snapshot.ps));
	*(SnapshotInfo_s *)(image + rvas[2]) = demo_defaultSnapInfo;
	((serverStatic_t *)(image + writer[1]))->clients = connections;
	((serverStaticHeader_t *)(image + writer[2]))->time = svsHeader.time;
	((level_locals_t *)(image + writer[3]))->clients = players;
	*(playerState_s *)(image + writer[4]) = demo_defaultPlayerState;
	if (useOriginal)
	{
		using Write = void (MS *)(msg_t *, bool);
		((Write)(image + writer[0]))(&msg, flags & 4);
	}
	else
		Demo_WritePlayerStates(&msg, flags & 4);
	msg.data = nullptr;
	memcpy(out.baseline, (useOriginal ? mapped : &demo)->snapshot.ps, sizeof(out.baseline));
}
}

extern "C" int CheckRecording(unsigned char *base, const unsigned int *addresses, const unsigned int *writer,
                              int flags, int count, int active, int session, int pm)
{
	image = base;
	rvas = addresses;
	Record(true, writer, flags, count, active, session, pm, game);
	Record(false, writer, flags, count, active, session, pm, rebuilt);
	// B0805: setting the server's liveStreamNoDelta flag still advances the baseline.
	if ((flags & 4) && count == 1 && active == 1 && session == 0 && pm == 0 && game.baseline[0].stats[0] != 100)
		return -1;
	return FirstDifference(game, rebuilt);
}

// Cross the implementations: read the game's film with the reconstruction and vice versa, record the
// followed player and play back that clip with an independent clock and a fresh baseline.
namespace
{
struct RoundTrip
{
	Result film;
	msg_t message;
	playerState_s clip;
};
RoundTrip originalRead, rebuiltRead;

int ReadFilmAndClip(bool useOriginal, Recording &film, int number, RoundTrip &out)
{
	memset(&out, 0, sizeof(out));
	demoMain *mapped = (demoMain *)(image + rvas[1]);
	demoMain *state = useOriginal ? mapped : &demo;
	demo_client = &selected;
	selected.type = DVAR_TYPE_INT;
	selected.current.integer = number;
	*(const dvar_t **)(image + rvas[3]) = demo_client;
	*(clientActive_t **)(image + rvas[4]) = &client;
	*(int *)(image + rvas[5]) = 1;
	mapped->state = demo.state = DEMO_STATE_PLAYING;
	mapped->header.isDemoClip = demo.header.isDemoClip = false;
	state->playbackInited = true;
	state->playback = &playback;
	memcpy(state->snapshot.ps, previous, sizeof(previous));
	playback.clipState = DEMO_CLIP_RECORD_CONTINUOUS;
	playback.clipRecordPS = demo_defaultPlayerState;
	playback.clipRecordingMsg = {};
	playback.clipRecordingMsg.data = out.film.bytes;
	playback.clipRecordingMsg.maxsize = sizeof(out.film.bytes);

	msg_t &input = out.film.input;
	input = film.msg;
	input.data = film.bytes;
	input.readOnly = 1;
	input.bit = 0;
	out.film.returned = ReadPlayers(useOriginal, &input, svsHeader.time);
	out.film.recorded = playback.clipRecordPS;
	out.film.clip = playback.clipRecordingMsg;
	memcpy(out.film.ps, state->snapshot.ps, sizeof(out.film.ps));
	if (input.overflowed || input.readcount != input.cursize || out.film.clip.overflowed)
		return -1;
	if (out.film.returned.clientNum != number || out.film.returned.commandTime != svsHeader.time)
		return -2;

	mapped->header.isDemoClip = demo.header.isDemoClip = true;
	playback.clipState = DEMO_CLIP_IDLE;
	playback.clipServerTime = 1250;
	for (auto &ps : state->snapshot.ps)
		ps = demo_defaultPlayerState;
	out.message = out.film.clip;
	out.message.bit = 0;
	out.message.readOnly = 1;
	out.clip = ReadPlayers(useOriginal, &out.message, svsHeader.time);
	if (out.message.overflowed || out.message.readcount != out.message.cursize)
		return -3;
	if (out.clip.clientNum != number || out.clip.commandTime != 1250 || out.clip.stats[0] != out.film.returned.stats[0])
		return -4;
	const hudelem_s &clock = out.film.returned.hud.current[0];
	if (clock.type == 9 && (out.clip.hud.current[0].time != clock.time - svsHeader.time + 1250 ||
	                       state->snapshot.ps[number].hud.current[0].time != clock.time))
		return -6;
	for (int i = 0; i < state->header.maxClients; ++i)
	{
		if (i != number && memcmp(&state->snapshot.ps[i], &demo_defaultPlayerState, sizeof(playerState_s)))
			return -5;
	}
	input.data = out.film.clip.data = out.message.data = nullptr;
	return 0;
}
}

extern "C" int CheckRoundTrip(unsigned char *base, const unsigned int *addresses, const unsigned int *writer,
                              int flags, int count, int session, int pm, int number)
{
	image = base;
	rvas = addresses;
	const int active = (1 << count) - 1;
	Record(true, writer, flags, count, active, session, pm, game);
	Record(false, writer, flags, count, active, session, pm, rebuilt);
	int result = ReadFilmAndClip(true, rebuilt, number, originalRead);
	if (result)
		return result;
	result = ReadFilmAndClip(false, game, number, rebuiltRead);
	if (result)
		return result;
	return FirstDifference(originalRead, rebuiltRead);
}
