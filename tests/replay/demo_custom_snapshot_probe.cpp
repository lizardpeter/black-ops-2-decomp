// Run the real bitstream routines on both sides. Record the order, arguments and bit positions of animation
// and destructible calls, the resulting message, newly initialized XAnimInfo slots and ZM actor state.
#include <string.h>

#include "demo/demo.h"
#include "cgame/cg_script_store.h"
#include "xanim/xanim_store.h"
#ifdef T6_STORE_ZM
#include "bgame/bg_animstatedef_store.h"
void Demo_WriteCustomSnapshotInformation_Actors(LocalClientNum_t localClientNum, msg_t *msg);
#endif

#define MS __attribute__((ms_abi))
demoMain demo;
centity_t *cg_entitiesArray[1];
cg_t *cgArray;
cgs_t *cgsArray;
short clientObjMap[64];
alignas(16) unsigned char objBuf[64 * 0x90];
XAnimInfo g_xAnimInfo[64];

static centity_t entities[64];
static XAnimTree_s trees[128];
static unsigned char *objects;
static unsigned int seed;
static msg_t message;
static int (MS *readBit)(msg_t *);
static int (MS *readBits)(msg_t *, int);
static void (MS *writeBits)(msg_t *, int, int);

struct Result
{
	msg_t msg;
	unsigned char data[384];
	XAnimInfo info[64];
#ifdef T6_STORE_ZM
	float times[32];
	float corpseTimes[8];
	int counts[8];
	int state[40];
#endif
	unsigned int count;
	unsigned int trace[4096];
};
static Result *out;

static unsigned int bits(float f)
{
	unsigned int n;
	memcpy(&n, &f, sizeof(n));
	return n;
}

template <typename... Args>
static void event(unsigned int kind, Args... args)
{
	unsigned int values[] = {kind, (unsigned int)message.bit, (unsigned int)args...};
	for (unsigned int v : values)
		out->trace[out->count++] = v;
}

int MSG_ReadBit(msg_t *msg) { return readBit(msg); }
int MSG_ReadBits(msg_t *msg, int n) { return readBits(msg, n); }
void MSG_WriteBits(msg_t *msg, int v, int n) { writeBits(msg, v, n); }

bool Com_IsDedicatedServer()
{
	event(1);
	return (seed & 127) == 0;
}

void Com_Error(errorParm_t code, const char *fmt, ...)
{
	event(2, code, strcmp(fmt, "You can't call this on the dedicated server, there is no local client!\n"));
}

XAnimTree_s *CScr_GetAnimTree(const centity_t *cent)
{
	event(3, cent - entities);
	return cent->tree;
}

unsigned int XAnimGetInfoIndex(const XAnimTree_s *tree, unsigned int anim)
{
	event(4, tree - trees, anim);
	unsigned int index = (tree - trees + anim + seed) % 32;
	return index % 3 ? index : 0;
}

unsigned int XAnimAllocInfoIndex(DObj *obj, unsigned int anim, int after, int cmd)
{
	const unsigned int index = (reinterpret_cast<unsigned char *>(obj) - objects) / 0x90;
	event(5, index, anim, after, cmd);
	return 32 + (index + anim) % 32;
}

void XAnimClearTreeGoalWeightsInternal(XAnimTree_s *tree, unsigned int info, float blend, int force, int cmd)
{
	event(6, tree - trees, info, bits(blend), force, cmd);
}

int XAnimSetCompleteGoalWeightNode(XAnimTree_s *tree, unsigned int info, float weight, float time, float rate,
                                  unsigned int name, unsigned int type, int cmd)
{
	event(7, tree - trees, info, bits(weight), bits(time), bits(rate), name, type, cmd);
	return 0;
}

void XAnimSetTime(XAnimTree_s *tree, unsigned int anim, float time, int cmd)
{
	event(8, tree - trees, anim, bits(time), cmd);
}

void Demo_Destructible_WriteGameState(msg_t &msg, LocalClientNum_t client)
{
	event(9, &msg == &message, client);
	MSG_WriteBits(&msg, 0x3FF, 16);
}

void Demo_Destructible_ReadGameState(msg_t &msg, LocalClientNum_t client)
{
	event(10, &msg == &message, client);
	MSG_ReadBits(&msg, 16);
}

static bool MS Dedicated() { return Com_IsDedicatedServer(); }
static void MS Error(errorParm_t code, const char *fmt) { Com_Error(code, fmt); }
static XAnimTree_s *MS Tree(const centity_t *cent) { return CScr_GetAnimTree(cent); }
static unsigned int MS Index(const XAnimTree_s *tree, unsigned int anim) { return XAnimGetInfoIndex(tree, anim); }
static unsigned int MS Alloc(DObj *obj, unsigned int anim, int after, int cmd)
{
	return XAnimAllocInfoIndex(obj, anim, after, cmd);
}
static void MS Clear(XAnimTree_s *tree, unsigned int info, float blend, int force, int cmd)
{
	XAnimClearTreeGoalWeightsInternal(tree, info, blend, force, cmd);
}
static int MS Weight(XAnimTree_s *tree, unsigned int info, float weight, float time, float rate,
                     unsigned int name, unsigned int type, int cmd)
{
	return XAnimSetCompleteGoalWeightNode(tree, info, weight, time, rate, name, type, cmd);
}
// The Store specializes XAnimSetTime for cmdIndex == -1, passing only the first three arguments.
static void MS Time(XAnimTree_s *tree, unsigned int anim, float time) { XAnimSetTime(tree, anim, time, -1); }
static void MS Write(msg_t &msg, LocalClientNum_t client) { Demo_Destructible_WriteGameState(msg, client); }
static void MS Read(msg_t &msg, LocalClientNum_t client) { Demo_Destructible_ReadGameState(msg, client); }

extern "C" void *CustomHook(int i)
{
	static void *hooks[] = {(void *)Dedicated, (void *)Error, (void *)Tree, (void *)Index, (void *)Alloc,
	                        (void *)Clear, (void *)Weight, (void *)Time, (void *)Write, (void *)Read};
	return hooks[i];
}

#ifdef T6_STORE_ZM
AnimStateDef *aiIndexMap[MAX_ACTORS];
static demoPlayback playback;
static cg_t cg;
static cgs_t cgs;

static void setupActors(char *base, const unsigned int *rva, demoMain &d)
{
	static XAnim_s anims[2];
	static AnimStateDef defs[2];
	static AnimState states[2][4];
	static AnimSubState subs[2][4][4];
	for (int i = 0; i < 2; ++i)
	{
		aiIndexMap[i] = &defs[i];
		defs[i].states = states[i];
		for (int j = 0; j < 4; ++j)
		{
			states[i][j].subStates = subs[i][j];
			for (int k = 0; k < 4; ++k)
				subs[i][j][k].animIndex = 16 * i + 4 * j + k;
		}
	}
	d.playback = &playback;
	cgArray = &cg;
	cgsArray = &cgs;
	if (base)
	{
		memcpy(base + rva[8], &cgArray, 8);
		memcpy(base + rva[9], &cgsArray, 8);
		memcpy(base + rva[10], aiIndexMap, sizeof(aiIndexMap));
	}
	memset(playback.actorAnimTimeAtJump, 0x55, sizeof(playback.actorAnimTimeAtJump));
	memset(playback.actorCorpseAnimTimeAtJump, 0x55, sizeof(playback.actorCorpseAnimTimeAtJump));
	memset(playback.actorCorpseOutOfSyncUseCount, 0x55, sizeof(playback.actorCorpseOutOfSyncUseCount));
	for (int i = 0; i < 40; ++i)
	{
		centity_t &cent = entities[22 + i];
		cent.packed_bits[0] = (i + seed) % 5 ? NEXT_VALID : 0;
		entityState_s &es = cent.nextState;
		es.lerp.u.actor.aiType = 0x100 | ((seed + i) & 1);
		es.actorAnimState.state = ((i + seed) & 3) | ((seed & 4) ? 0x100 : 0);
		es.actorAnimState.subState = (i / 4 + seed) & 3;
		es.lerp.useCount = static_cast<short>(seed + i * 37);
	}
	for (int i = 0; i < 32; ++i)
	{
		actorInfo_t &actor = cg.bgs.actorinfo[i];
		actor.actorNum = i;
		actor.animInfo.lerp.animationState = 100 + i;
		actor.animInfo.lerp.bAnimating = i & 1;
		actor.modelChecksum = i * 17;
		actor.pXAnimTree = (seed & 8) ? nullptr : &trees[i];
		trees[i].anims = &anims[0];
	}
	for (int i = 0; i < 8; ++i)
	{
		actorInfo_t &corpse = cgs.actorCorpseInfo[i];
		corpse = cg.bgs.actorinfo[(seed + 3 * i) & 31];
		switch ((i + seed / 8) % 6)
		{
		case 1: ++corpse.animInfo.lerp.animationState; break;
		case 2: ++corpse.animInfo.lerp.bAnimating; break;
		case 3: ++corpse.modelChecksum; break;
		case 4: case 5:
			corpse.pXAnimTree = &trees[32 + i];
			corpse.pXAnimTree->anims = &anims[(i + seed / 8) % 6 - 4];
			break;
		}
	}
}
#endif

extern "C" unsigned int CustomSize() { return sizeof(Result); }

extern "C" void CustomRun(char *base, const unsigned int *rva, unsigned int entry, int op, unsigned int input,
                          int clients, int size, int split, int start, const unsigned char *data, Result *result)
{
	out = result;
	memset(out, 0, sizeof(*out));
	seed = input;
	demoMain &d = base ? *reinterpret_cast<demoMain *>(base + rva[0]) : demo;
	objects = base ? reinterpret_cast<unsigned char *>(base + rva[3]) : objBuf;
	XAnimInfo *info = base ? reinterpret_cast<XAnimInfo *>(base + rva[4]) : g_xAnimInfo;
	cg_entitiesArray[0] = entities;
	if (base)
	{
		readBit = reinterpret_cast<decltype(readBit)>(base + rva[5]);
		readBits = reinterpret_cast<decltype(readBits)>(base + rva[6]);
		writeBits = reinterpret_cast<decltype(writeBits)>(base + rva[7]);
		memcpy(base + rva[1], cg_entitiesArray, 8);
	}
	d.header.maxClients = clients;
	const short anim[] = {0, 0x400, 1, 2, 0x405, 0x7FF, -2};
	for (int i = 0; i < 64; ++i)
	{
		entities[i].tree = &trees[i];
		clientObjMap[i] = (seed + i) % 7 ? i + 1 : 0;
		XAnimTree_s *tree = &trees[i + 64];  // The object's tree can differ from the entity's.
		if (i < 63)
			memcpy(objects + (i + 1) * 0x90, &tree, 8);
		if (i < clients)
		{
			playerState_s &ps = d.snapshot.ps[i];
			ps.commandTime = static_cast<int>((seed + i) % 5) - 1;
			ps.torsoAnim = anim[(seed / 7 + i) % 7];
			ps.legsAnim = anim[(seed + i / 2) % 7];
		}
	}
	if (base)
		memcpy(base + rva[2], clientObjMap, sizeof(clientObjMap));
	memset(info, 0x55, sizeof(out->info));
	const float times[] = {-1.0f, 0.0f, 0.1f, 0.5f, 0.99999f, 1.0f, 2.0f, 1.0e20f, __builtin_nanf("")};
	for (int i = 0; i < 64; ++i)
		info[i].state.currentAnimTime = times[(seed / 3 + i) % 9];
#ifdef T6_STORE_ZM
	setupActors(base, rva, d);
#endif
	memcpy(out->data, data, sizeof(out->data));
	message = {};
	message.data = out->data;
	message.maxsize = size;
	message.bit = start;
	if (op == 0)
	{
		message.readcount = start != 0;
		message.cursize = split;
		message.splitData = out->data + split;
		message.splitSize = size - split;
	}
	else
		message.cursize = start != 0;

	if (base)
	{
		using Original = void (MS *)(LocalClientNum_t, msg_t *);
		reinterpret_cast<Original>(base + entry)(LOCAL_CLIENT_0, &message);
	}
	else if (!op)
		Demo_ReadCustomSnapshotInformation(LOCAL_CLIENT_0, &message);
	else if (op == 1)
		Demo_WriteCustomSnapshotInformation(LOCAL_CLIENT_0, &message);
#ifdef T6_STORE_ZM
	else
		Demo_WriteCustomSnapshotInformation_Actors(LOCAL_CLIENT_0, &message);
	memcpy(out->times, playback.actorAnimTimeAtJump, sizeof(out->times));
	memcpy(out->corpseTimes, playback.actorCorpseAnimTimeAtJump, sizeof(out->corpseTimes));
	memcpy(out->counts, playback.actorCorpseOutOfSyncUseCount, sizeof(out->counts));
	for (int i = 0; i < 32; ++i)
		out->state[i] = cg.bgs.actorinfo[i].animInfo.lerp.animationState;
	for (int i = 0; i < 8; ++i)
		out->state[32 + i] = cgs.actorCorpseInfo[i].animInfo.lerp.animationState;
#endif
	out->msg = message;
	out->msg.data = out->msg.splitData = nullptr;
	memcpy(out->info, info, sizeof(out->info));
}
