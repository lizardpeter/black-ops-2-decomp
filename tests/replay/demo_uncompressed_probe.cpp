// Keep the original network field tables and bit-level delta writers on both sides. Drive the full
// reconstructed snapshot through the custom information and config string writers. Also exercise
// generation, embedding and indexing together, without local player models or registered dvars.
#include <string.h>
#include "client/client.h"
#include "client/cl_parse.h"
#include "cgame/cg_local.h"
#include "demo/demo.h"
#include "demo/demo_bits.h"
#include "server/server.h"
#include "universal/dvar.h"

#define MS __attribute__((ms_abi))
demoMain demo;
SnapshotInfo_s demo_defaultSnapInfo;
playerState_s demo_defaultPlayerState;
const dvar_t *demo_client;
clientActive_t *clients;
clientConnection_t *clientConnections;
int msgInit;
const void *configStringTable;
int g_dvarCount;
dvar_t *s_sortedDvars[1];
char info2[0x5000];
int cl_maxLocalClients;
clientStatic_t cls;
serverStatic_t svs;
serverStaticHeader_t svsHeader;
GlassesClient *clGlasses;
centity_t *cg_entitiesArray[1];
short clientObjMap[64];
unsigned char objBuf[0x90];

static clientActive_t client;
static centity_t entities[64];
static char *image;
static const unsigned int *addr;

struct Result
{
	msg_t message;
	SnapshotInfo_s info;
	vec3_t mapCenter;
	int frames, matchStates, clients, actors, entities, archived;
	int order;
	demoKeyFrame frame;
	int index, cursor, lastCmd, lastTime;
	bool generated, force, writeCommands;
	unsigned char data[65536];
};
static Result *out;

extern "C" void *MS SnapshotCopy(void *dest, const void *src, size_t n) { return memcpy(dest, src, n); }
extern "C" void *MS SnapshotSet(void *dest, int c, size_t n) { return memset(dest, c, n); }
extern "C" int MS SnapshotCompare(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }
int LongNoSwap(int value);
int (*_BigLong)(int) = LongNoSwap;

int Dvar_GetInt(const dvar_t *dvar)
{
	using F = int (MS *)(const dvar_t *);
	return reinterpret_cast<F>(image + addr[13])(dvar);
}

const NetFieldList *MSG_GetNetFieldList(netFieldTypes_t type, bool playing)
{
	using F = const NetFieldList *(MS *)(netFieldTypes_t, bool);
	return reinterpret_cast<F>(image + addr[14])(type, playing);
}

int MSG_WriteDeltaStruct(SnapshotInfo_s *info, msg_t *msg, int time, const unsigned char *from, const unsigned char *to,
                         int force, int count, int bits, const NetField *fields, int change, int skip, bool entity)
{
	using F = int (MS *)(SnapshotInfo_s *, msg_t *, int, const unsigned char *, const unsigned char *, int, int,
	                     int, const NetField *, int, int, bool);
	return reinterpret_cast<F>(image + addr[15])(info, msg, time, from, to, force, count, bits, fields, change, skip, entity);
}

void MSG_WriteDeltaPlayerstate(SnapshotInfo_s *info, msg_t *msg, int time, const playerState_s *from, const playerState_s *to)
{
	using F = void (MS *)(SnapshotInfo_s *, msg_t *, int, const playerState_s *, const playerState_s *);
	reinterpret_cast<F>(image + addr[16])(info, msg, time, from, to);
}

int MSG_WriteEntity(SnapshotInfo_s *info, msg_t *msg, int deltaFrom, int deltaTo, int time,
                    const entityState_s *from, const entityState_s *to, DeltaFlags flags)
{
	using F = int (MS *)(SnapshotInfo_s *, msg_t *, int, int, int, const entityState_s *, const entityState_s *, DeltaFlags);
	return reinterpret_cast<F>(image + addr[17])(info, msg, deltaFrom, deltaTo, time, from, to, flags);
}

void MSG_WriteEntityIndex(const SnapshotInfo_s *info, msg_t *msg, int index, int bits)
{
	using F = void (MS *)(const SnapshotInfo_s *, msg_t *, int, int);
	reinterpret_cast<F>(image + addr[18])(info, msg, index, bits);
}

bool Com_IsDedicatedServer() { return false; }
void SV_SetServerStaticHeader() { out->order = out->order * 10 + 1; }
void GlassCl_WriteDemoSnapshot(int, msg_t *msg)
{
	out->order = out->order * 10 + 2;
	MSG_WriteBitInline(msg, true);
}
void Demo_Destructible_WriteGameState(msg_t &msg, LocalClientNum_t clientNum)
{
	out->order = out->order * 10 + 3 + clientNum;
	MSG_WriteBitsInline(&msg, 0x3FF, 16);
}
void Dvar_Sort() { out->order = out->order * 10 + 4; }

void MSG_WriteExpGolomb0(msg_t *msg, unsigned int value)
{
	using F = void (MS *)(msg_t *, unsigned int);
	reinterpret_cast<F>(image + addr[19])(msg, value);
}

void MSG_WriteBigString(msg_t *msg, const char *s)
{
	using F = void (MS *)(msg_t *, const char *);
	reinterpret_cast<F>(image + addr[20])(msg, s);
}

int CCS_FindConfigStringRow(const char *s, int previousRow)
{
	using F = int (MS *)(const char *, int);
	return reinterpret_cast<F>(image + addr[21])(s, previousRow);
}

void MSG_Embed(msg_t *dest, msg_t *src)
{
	using F = void (MS *)(msg_t *, msg_t *);
	reinterpret_cast<F>(image + addr[22])(dest, src);
}

void Demo_WriteClipCommandsInternal(LocalClientNum_t, msg_t *msg, bool)
{
	out->order = 5;
	MSG_WriteBitsInline(msg, 13, 5);
}

extern "C" bool MS SnapshotDedicated() { return Com_IsDedicatedServer(); }
extern "C" void MS SnapshotHeader() { SV_SetServerStaticHeader(); }
extern "C" void MS SnapshotGlass(int unused, msg_t *msg) { GlassCl_WriteDemoSnapshot(unused, msg); }
extern "C" void MS SnapshotDestructible(msg_t &msg, LocalClientNum_t n) { Demo_Destructible_WriteGameState(msg, n); }
extern "C" void MS SnapshotSort() { Dvar_Sort(); }
extern "C" void MS SnapshotClip(LocalClientNum_t n, msg_t *msg, bool params)
{
	Demo_WriteClipCommandsInternal(n, msg, params);
}

static void setupStates(demoSnapshotData &snap, int flags, int seed)
{
	snap.messageNum = 300 + seed;
	snap.serverCommandNum = 10 + seed;
	snap.serverTime = 10000 + seed;
	snap.physicsTime = 9000 + seed;
	snap.snapFlags = seed & 7;
	snap.matchState.archivedState.bombTimer[0] = seed * 5;
	for (int i = 0; i < 18; ++i)
	{
		playerState_s &ps = snap.ps[i];
		ps.commandTime = (i + seed) % 4 ? i + 100 : 0;
		ps.clientNum = (i + 1) % 18;
		ps.vehicleState.entity = 0x3FF;
		ps.stats[0] = 5 + i;
		ps.origin[1] = i * 2.0f;
	}
	snap.prevNumEntities = 0;
	for (int i = 0; i < 1024; ++i)
		snap.ent[i].eType = -1;
	if (flags & 32)
	{
		const int indices[] = {0, 7, 69, 1022};
		for (int i : indices)
		{
			client.entityBaselines[i].number = i;
			client.entityBaselines[i].time2 = 3 * i;
			snap.ent[i].number = i;
			snap.ent[i].eType = ET_GENERAL;
			snap.ent[i].time2 = seed + i;
			snap.entClientMask[i][0] = (i == 7 || i == 69) ? 0x2AAAA : 0;
			snap.entClientMask[i][1] = i == 1022;
			++snap.prevNumEntities;
		}
	}
	snap.prevNumClients = 0;
	for (int i = 0; i < 18; ++i)
	{
		const bool present = (flags & 64) && (i == 0 || i == 9 || i == 17);
		snap.client[i].clientIndex = present ? i : -1;
		snap.prevNumClients += present;
	}
	snap.prevNumActors = 0;
	for (int i = 0; i < 32; ++i)
	{
		const bool present = (flags & 128) && (i == 0 || i == 15 || i == 31);
		snap.actor[i].actorIndex = present ? i : -1;
		snap.prevNumActors += present;
	}
}

void Demo_WriteKeyFrameInformation(LocalClientNum_t localClientNum);

static void runKeyFrame(demoMain &d, bool original, int flags, int seed)
{
	static demoPlayback playback;
	static clientConnection_t clc;
	static unsigned char ring[0x500000];
	clientConnections = &clc;
	*reinterpret_cast<clientConnection_t **>(image + addr[23]) = clientConnections;
	msgInit = 1;
	*reinterpret_cast<int *>(image + addr[24]) = msgInit;
	client.serverTime = d.snapshot.serverTime;
	clc.serverCommandSequence = d.snapshot.serverCommandNum;
	d.header.isDemoClip = flags & 2;
	d.playbackInited = true;
	d.playback = &playback;
	d.msg.data = d.msgBuf0;
	d.msg.bit = seed;
	d.msg.data[seed >> 3] = seed;
	d.totalSize = 99999;
	d.memBlock.compressedSize = seed;
	memset(playback.keyFrame, 0, sizeof(playback.keyFrame));
	playback.clipServerTime = 7000 + seed;
	playback.clipTime = 6000 + seed;
	playback.keyframeIndex = seed % 250;
	playback.keyframeBufferIndex = (flags & 4) ? 0x500000 : 20;
	playback.keyframeBuf = ring;
	playback.lastProcessedCmd = 123;
	playback.forceWriteClipCommands = false;
	playback.forceKeyframe = true;
	memset(ring, 0xCC, sizeof(out->data) + 20);
	if (original)
	{
		using Generate = void (MS *)(LocalClientNum_t, demoSnapshotData *);
		using Write = void (MS *)(LocalClientNum_t);
		reinterpret_cast<Generate>(image + addr[25])(LOCAL_CLIENT_0, &d.snapshot);
		reinterpret_cast<Write>(image + addr[26])(LOCAL_CLIENT_0);
	}
	else
	{
		Demo_GenerateKeyFrameSnapshot(LOCAL_CLIENT_0, &d.snapshot);
		Demo_WriteKeyFrameInformation(LOCAL_CLIENT_0);
	}
	out->message = playback.keyframeMsg;
	out->frame = playback.keyFrame[playback.keyframeIndex];
	out->index = playback.keyframeIndex;
	out->cursor = playback.keyframeBufferIndex;
	out->lastTime = d.lastProcessedTime;
	out->lastCmd = playback.lastProcessedCmd;
	out->generated = playback.keyframeGenerated;
	out->force = playback.forceKeyframe;
	out->writeCommands = playback.forceWriteClipCommands;
	memcpy(out->data, ring + out->frame.keyframeBufferStart, sizeof(out->data));
}

extern "C" unsigned int UncompressedSize() { return sizeof(Result); }

extern "C" void UncompressedRun(char *base, const unsigned int *rva, bool original, int flags, int seed,
                                int capacity, int start, Result *result)
{
	static dvar_t selected;
	image = base;
	addr = rva;
	out = result;
	memset(out, 0, sizeof(*out));
	demoMain &mapped = *reinterpret_cast<demoMain *>(base + rva[1]);
	SnapshotInfo_s &info = *reinterpret_cast<SnapshotInfo_s *>(base + rva[2]);
	serverStatic_t &server = original ? *reinterpret_cast<serverStatic_t *>(base + rva[8]) : svs;
	serverStaticHeader_t &header = original ? *reinterpret_cast<serverStaticHeader_t *>(base + rva[9]) : svsHeader;
	clients = &client;
	cl_maxLocalClients = 1;
	cg_entitiesArray[0] = entities;
	clGlasses = flags & 8 ? reinterpret_cast<GlassesClient *>(&client) : nullptr;
	selected.type = DVAR_TYPE_INT;
	selected.current.integer = seed % 18;
	demo_client = &selected;
	demo.header.version = 8;
	demo.header.maxClients = flags & 1 ? 18 : (flags & 4 ? 0 : 3);
	demo.header.hasExtraNetworkProfileData = flags & 16;
	demo.state = DEMO_STATE_PLAYING;
	demo_defaultSnapInfo = {};
	demo_defaultSnapInfo.demoSnapshot = true;
	demo_defaultSnapInfo.fromBaseline = seed & 1;
	demo_defaultPlayerState.vehicleState.entity = 0x3FF;
	demo_defaultPlayerState.stats[0] = seed;
	mapped.header = demo.header;
	mapped.state = demo.state;
	info = demo_defaultSnapInfo;
	*reinterpret_cast<playerState_s *>(base + rva[3]) = demo_defaultPlayerState;
	*reinterpret_cast<const dvar_t **>(base + rva[4]) = demo_client;
	*reinterpret_cast<clientActive_t **>(base + rva[5]) = clients;
	*reinterpret_cast<int *>(base + rva[6]) = cl_maxLocalClients;
	*reinterpret_cast<GlassesClient **>(base + rva[10]) = clGlasses;
	*reinterpret_cast<centity_t **>(base + rva[11]) = entities;
	memset(base + rva[12], 0, sizeof(clientObjMap));
	for (int i = 0; i < 3; ++i)
	{
		cls.mapCenter[i] = 10.0f * i + seed;
		server.mapCenter[i] = -1.0f;
	}
	clientStatic_t &mappedCls = *reinterpret_cast<clientStatic_t *>(base + rva[7]);
	mappedCls.mapCenter = cls.mapCenter;
	// No table installed. Include an early literal and a nonempty final config string.
	gameState_t &state = original ? mappedCls.gameState : cls.gameState;
	strcpy(state.stringData + 1, "demo");
	state.stringOffsets[0] = flags & 1;
	state.stringOffsets[2804] = (flags >> 3) & 1;
	header.nextCachedSnapshotFrames = 10 + seed;
	header.nextCachedSnapshotMatchStates = 20 + seed;
	header.nextCachedSnapshotClients = 30 + seed;
	header.nextCachedSnapshotActors = 40 + seed;
	header.nextCachedSnapshotEntities = 50 + seed;
	header.archivedEntityCount = 60 + seed;
	demoSnapshotData &snap = original ? mapped.snapshot : demo.snapshot;
	setupStates(snap, flags, seed);
	msg_t &msg = out->message;
	msg.data = out->data;
	msg.maxsize = capacity;
	msg.cursize = start != 0;
	msg.bit = start;
	msg.lastEntityRef = 99;
	out->data[0] = (1 << start) - 1;
	if (capacity < 0)
		runKeyFrame(original ? mapped : demo, original, flags, seed);
	else if (original)
	{
		using F = void (MS *)(LocalClientNum_t, msg_t *, demoSnapshotData *, bool);
		reinterpret_cast<F>(base + rva[0])(LOCAL_CLIENT_0, &msg, &snap, flags & 2);
	}
	else
		Demo_GenerateUncompressedSnapshot(LOCAL_CLIENT_0, &msg, &snap, flags & 2);
	out->message.data = nullptr;
	out->info = original ? info : demo_defaultSnapInfo;
	out->mapCenter = server.mapCenter;
	out->frames = server.nextCachedSnapshotFrames;
	out->matchStates = server.nextCachedSnapshotMatchStates;
	out->entities = server.nextCachedSnapshotEntities;
	out->clients = server.nextCachedSnapshotClients;
	out->actors = server.nextCachedSnapshotActors;
	out->archived = server.archivedEntityCount;
}
