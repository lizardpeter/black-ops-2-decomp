// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj)
#ifdef T6_STORE
#include "demo/demo.h"
#include "demo/demo_bits.h"
#include "cgame_mp/cg_local_mp.h"
#include "universal/dvar.h"

void MSG_Embed(msg_t *dest, msg_t *src);
extern const dvar_t *demo_keyframerate;

// 00912400  demo/demo_playback.cpp:3665 (Store MP 1405E4730, ZM 1405E4640)
bool Demo_ShouldGenerateKeyFrameSnapshot(LocalClientNum_t localClientNum, int time)
{
	// CG_IsFullyInitialized is inlined for the Store's one local client.
	if (!Demo_IsEnabled() || !demo.playbackInited || !demo.playback->keyframeBuf || !cgArray || !cgArray->nextSnap)
		return false;

	if (Demo_IsPlaying() && (demo.playbackMode & 1))
		return demo.lastProcessedTime == -1;
	if (demo.lastProcessedTime == -1 || demo.playback->forceKeyframe)
		return true;

	// Subtract on the 32-bit clock before dividing into whole seconds.
	const int interval = Dvar_GetInt(demo_keyframerate);
	const int elapsed = static_cast<int>(static_cast<unsigned int>(time) - demo.lastProcessedTime);
	return elapsed / 1000 >= interval;
}

// 00918B90  demo/demo_playback.cpp:3705 (Store MP 1405E4830, ZM 1405E4740).
void Demo_GenerateKeyFrameSnapshot(LocalClientNum_t localClientNum, demoSnapshotData *snapshot)
{
	msg_t msg;
	MSG_InitInline(&msg, demo.msgBuf1, sizeof(demo.msgBuf1));
	if (Demo_IsPlaying() && demo.header.isDemoClip)
	{
		demo.playback->forceWriteClipCommands = true;
		Demo_WriteClipCommandsInternal(localClientNum, &msg, false);
	}
	// B0828: like the server, always take the live demo snapshot, ignoring the argument.
	Demo_GenerateUncompressedSnapshot(localClientNum, &msg, &demo.snapshot, true);

	MSG_InitInline(&demo.playback->keyframeMsg, demo.memBlock.compressedMsgBuf, sizeof(demo.memBlock.compressedMsgBuf));
	MSG_Embed(&demo.playback->keyframeMsg, &msg);
	// B0829: mark it generated even if the embedded message did not fit.
	demo.playback->keyframeGenerated = true;
	demo.playback->forceKeyframe = false;
}
#endif
