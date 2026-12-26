// Keep all 250 bookmarks and the copied bytes, including guard bytes on both sides of the destination.
#include <string.h>

#include "demo/demo.h"
#include "client/client.h"

demoMain demo;
int cl_maxLocalClients;
clientActive_t *clients;
clientConnection_t *clientConnections;
static clientActive_t cl;
static clientConnection_t clc;
static demoPlayback playback;
static unsigned char ring[0x500000 + 2];

void Demo_WriteKeyFrameInformation(LocalClientNum_t localClientNum);

struct Result
{
	demoKeyFrame frames[250];
	int index;
	int cursor;
	int lastCmd;
	int lastTime;
	bool generated;
	unsigned char copied[65536 + 2];
};

extern "C" __attribute__((ms_abi)) void *IndexCopy(void *dest, const void *src, size_t size)
{
	return memcpy(dest, src, size);
}

extern "C" unsigned int IndexSize() { return sizeof(Result); }

extern "C" void IndexRun(char *base, const unsigned int *rva, int index, int cursor, int size,
                         int flags, int seed, Result *out)
{
	demoMain &d = base ? *reinterpret_cast<demoMain *>(base + rva[1]) : demo;
	cl_maxLocalClients = 1;
	clients = &cl;
	clientConnections = &clc;
	if (base)
	{
		*reinterpret_cast<int *>(base + rva[2]) = cl_maxLocalClients;
		memcpy(base + rva[3], &clients, 8);
		memcpy(base + rva[4], &clientConnections, 8);
	}
	cl.serverTime = 10000 + seed;
	clc.serverCommandSequence = 20000 - seed;
	d.playback = &playback;
	d.playbackInited = flags & 1;
	d.state = flags & 2 ? DEMO_STATE_PLAYING : DEMO_STATE_RECORDING;
	d.header.isDemoClip = flags & 4;
	d.lastProcessedTime = -1;
	d.totalSize = 123456 + seed;
	d.memBlock.compressedSize = 100 + seed * 3;
	d.msg.overflowed = flags & 8 ? 1 : 0;
	d.msg.data = d.msgBuf0;
	d.msg.cursize = 4096 + seed;
	d.msg.bit = seed * 13 % (d.msg.cursize * 8);
	d.msg.readcount = d.msg.bit / 8 + 1;
	d.msg.lastEntityRef = seed - 200;
	d.msg.data[d.msg.bit / 8] = seed * 29;
	playback.clipServerTime = 111 + seed;
	playback.clipTime = 222 + seed;
	playback.keyframeIndex = index;
	playback.keyframeBufferIndex = cursor;
	playback.lastProcessedCmd = 333 + seed;
	playback.keyframeGenerated = true;
	playback.keyframeBuf = ring + 1;
	playback.keyframeMsg.data = d.memBlock.compressedMsgBuf;
	playback.keyframeMsg.cursize = size;
	for (int i = 0; i < size; ++i)
		playback.keyframeMsg.data[i] = i * 23 + seed;

	const int start = cursor + size > 0x500000 ? 0 : cursor;
	memset(ring + start, 0xAA, size + 2);
	memset(playback.keyFrame, 0x55, sizeof(playback.keyFrame));
	// Adjacent, equal, enclosing, contained and partially overlapping ranges, including zero-sized ones.
	const int offsets[] = {-size - 1, -size, -size + 1, -1, 0, 1, size - 1, size, size + 1};
	const int sizes[] = {0, 1, size / 2, size, size + 1, size + 2, 2 * size + 2};
	for (int i = 0; i < 250; ++i)
	{
		demoKeyFrame &frame = playback.keyFrame[i];
		const int from = start + offsets[i % 9];
		frame.keyframeBufferStart = from < 0 ? 0 : from;
		frame.size = sizes[(i / 9) % 7];
		frame.keyframeSnapshotTime = i * 20;
	}
	if (base)
	{
		using Original = void (__attribute__((ms_abi)) *)(LocalClientNum_t);
		reinterpret_cast<Original>(base + rva[0])(LOCAL_CLIENT_0);
	}
	else
		Demo_WriteKeyFrameInformation(LOCAL_CLIENT_0);

	memcpy(out->frames, playback.keyFrame, sizeof(out->frames));
	out->index = playback.keyframeIndex;
	out->cursor = playback.keyframeBufferIndex;
	out->lastCmd = playback.lastProcessedCmd;
	out->lastTime = d.lastProcessedTime;
	out->generated = playback.keyframeGenerated;
	memcpy(out->copied, ring + start, size + 2);
}
