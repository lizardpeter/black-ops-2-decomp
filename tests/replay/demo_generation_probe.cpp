// Keyframe generation, with the original MSG_Embed operating on each side's own source and destination.
#include <string.h>
#include "demo/demo.h"
#include "demo/demo_bits.h"

#define MS __attribute__((ms_abi))
demoMain demo;
int msgInit;
static demoMain *current;
static int *initialized;
static unsigned int flags;
static int length;
static void (MS *embed)(msg_t *, msg_t *);

struct Result
{
	msg_t beforeClip;
	msg_t beforeSnapshot;
	msg_t output;
	unsigned char data[65536];
	int order;
	int clipClient;
	int snapClient;
	bool clipForce;
	bool clipParams;
	bool globalSnapshot;
	bool allPlayers;
	bool keyframeBuffer;
	bool generated;
	bool force;
	bool writeCommands;
	int ready;
};
static Result *out;

extern "C" void MSG_InitHuffman()
{
	out->order = 10 * out->order + 1;
	*initialized = 1;
}

static msg_t capture(msg_t *msg)
{
	msg_t copy = *msg;
	copy.data = (msg->data == current->msgBuf1) ? nullptr : msg->data;
	return copy;
}

void Demo_WriteClipCommandsInternal(LocalClientNum_t client, msg_t *msg, bool params)
{
	out->order = 10 * out->order + 2;
	out->clipClient = client;
	out->clipForce = current->playback->forceWriteClipCommands;
	out->clipParams = params;
	out->beforeClip = capture(msg);
	msg->cursize = 1;
	msg->bit = 5;
	msg->data[0] = 0x15;
}

void Demo_GenerateUncompressedSnapshot(LocalClientNum_t client, msg_t *msg, demoSnapshotData *snap, bool all)
{
	out->order = 10 * out->order + 3;
	out->snapClient = client;
	out->globalSnapshot = snap == &current->snapshot;
	out->allPlayers = all;
	out->beforeSnapshot = capture(msg);
	if (flags & 1)
		*initialized = 0;
	msg->overflowed = (flags & 2) != 0;
	msg->cursize = length;
	msg->bit = length ? length * 8 - (flags & 7) : 0;
	for (int i = 0; i < length; ++i)
		msg->data[i] = (i * 51 + flags) & 255;
}

void MSG_Embed(msg_t *dest, msg_t *src)
{
	embed(dest, src);
}

extern "C" void MS GenerateInit() { MSG_InitHuffman(); }
extern "C" void MS GenerateClip(LocalClientNum_t n, msg_t *msg, bool params)
{
	Demo_WriteClipCommandsInternal(n, msg, params);
}
extern "C" void MS GenerateSnap(LocalClientNum_t n, msg_t *msg, demoSnapshotData *s, bool all)
{
	Demo_GenerateUncompressedSnapshot(n, msg, s, all);
}
extern "C" void *MS GenerateCopy(void *dest, const void *src, size_t bytes)
{
	return memcpy(dest, src, bytes);
}

extern "C" unsigned int GenerateSize() { return sizeof(Result); }

extern "C" void GenerateRun(char *base, const unsigned int *rva, int state, int mask, int bytes, Result *result)
{
	static demoPlayback playback;
	static demoSnapshotData other;
	out = result;
	memset(out, 0, sizeof(*out));
	flags = mask;
	length = bytes;
	current = base ? reinterpret_cast<demoMain *>(base + rva[1]) : &demo;
	initialized = base ? reinterpret_cast<int *>(base + rva[2]) : &msgInit;
	if (base)
		embed = reinterpret_cast<decltype(embed)>(base + rva[3]);
	*initialized = (mask >> 2) & 1;
	current->state = static_cast<demoState>(state);
	current->header.isDemoClip = mask & 8;
	current->playback = &playback;
	memset(current->memBlock.compressedMsgBuf, 0xCC, sizeof(current->memBlock.compressedMsgBuf));
	memset(&playback.keyframeMsg, 0x55, sizeof(playback.keyframeMsg));
	playback.forceKeyframe = mask & 16;
	playback.forceWriteClipCommands = mask & 32;
	playback.keyframeGenerated = mask & 64;
	demoSnapshotData *arg = (mask & 128) ? &other : nullptr;
	if (base)
	{
		using Original = void (MS *)(LocalClientNum_t, demoSnapshotData *);
		reinterpret_cast<Original>(base + rva[0])(LOCAL_CLIENT_0, arg);
	}
	else
		Demo_GenerateKeyFrameSnapshot(LOCAL_CLIENT_0, arg);
	out->output = playback.keyframeMsg;
	out->keyframeBuffer = out->output.data == current->memBlock.compressedMsgBuf;
	out->output.data = nullptr;
	memcpy(out->data, current->memBlock.compressedMsgBuf, sizeof(out->data));
	out->generated = playback.keyframeGenerated;
	out->force = playback.forceKeyframe;
	out->writeCommands = playback.forceWriteClipCommands;
	out->ready = *initialized;
}
