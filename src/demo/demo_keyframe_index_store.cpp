// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj)
#ifdef T6_STORE
#include <string.h>

#include "demo/demo.h"
#include "client/client.h"

// 009124B0  demo/demo_playback.cpp:3739 (Store MP 1405E4960, ZM 1405E4870).
void Demo_WriteKeyFrameInformation(LocalClientNum_t localClientNum)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	clientConnection_t *clc = CL_GetLocalClientConnection(localClientNum);
	demoPlayback *playback = demo.playback;
	if (playback->keyframeBufferIndex + playback->keyframeMsg.cursize > 0x500000)
		playback->keyframeBufferIndex = 0;

	const int start = playback->keyframeBufferIndex;
	const int end = start + playback->keyframeMsg.cursize;
	for (demoKeyFrame &old : playback->keyFrame)
	{
		// B0830: the endpoint checks miss an old frame enclosing the entire new range.
		const int oldStart = old.keyframeBufferStart;
		const int oldEnd = oldStart + old.size;
		if ((oldStart >= start && oldStart < end) || (oldEnd > start && oldEnd <= end))
			old.keyframeSnapshotTime = -1;
	}

	playback->keyframeIndex = (playback->keyframeIndex + 1) % 250;
	demoKeyFrame &frame = playback->keyFrame[playback->keyframeIndex];
	frame.demoFileMemoryBlockStart = demo.totalSize - 8 - demo.memBlock.compressedSize;
	frame.keyframeBufferStart = start;
	frame.firstCmdSequence = playback->lastProcessedCmd;
	frame.size = playback->keyframeMsg.cursize;

	// MSG_SetBookmark, inlined.
	frame.msgBookmark.overflowed = demo.msg.overflowed;
	frame.msgBookmark.cursize = demo.msg.cursize;
	frame.msgBookmark.bit = demo.msg.bit;
	frame.msgBookmark.lastEntityRef = demo.msg.lastEntityRef;
	frame.msgBookmark.bitByte = demo.msg.data[demo.msg.bit >> 3];
	frame.msgBookmark.readcount = demo.msg.readcount;

	memcpy(playback->keyframeBuf + start, playback->keyframeMsg.data, playback->keyframeMsg.cursize);
	playback->keyframeBufferIndex += playback->keyframeMsg.cursize;
	if (Demo_IsPlaying() && demo.header.isDemoClip)
	{
		frame.keyframeClipServerTime = playback->clipServerTime;
		frame.keyframeSnapshotTime = demo.playbackInited ? playback->clipTime : 0;
		demo.lastProcessedTime = demo.playbackInited ? playback->clipTime : 0;
	}
	else
	{
		frame.keyframeSnapshotTime = cl->serverTime;
		demo.lastProcessedTime = cl->serverTime;
	}
	playback->lastProcessedCmd = clc->serverCommandSequence;
	playback->keyframeGenerated = false;
}
#endif
