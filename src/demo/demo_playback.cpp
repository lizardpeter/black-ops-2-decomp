// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj)
//
// Demo playback: whether it is set up, which the demo camera checks read, and the theater snapshot readers that
// rebuild a recorded match from a demo file.
#define T6_SOURCE "demo/demo_playback.cpp"

#include <string.h>

#include "t6_static.h"
#include "client/client.h"
#include "client/cl_parse.h"
#include "demo/demo.h"
#include "server/server.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

// 00910420  demo/demo_playback.cpp:867 (inlined in the Store build)
bool Demo_IsPlaybackInited()
{
	return demo.playbackInited;
}

#ifdef T6_STORE
extern const dvar_t *demo_client;           // demo_common.cpp
extern SnapshotInfo_s demo_defaultSnapInfo;  // demo_common.cpp
extern entityState_s demo_defaultEntityState;

// The clip being recorded while a theater film plays (DEMO_CLIP_RECORD_CONTINUOUS).
static bool Demo_IsRecordingClip()
{
	return demo.playbackInited && demo.playback->clipState == DEMO_CLIP_RECORD_CONTINUOUS;
}

// MSG_WriteBits, MSG_WriteBit1 and MSG_WriteBit0 as the Store inlines them into the clip writes: whole bytes are
// started at cursize, bits fill each byte from its low end.
static void MSG_WriteBitsInline(msg_t *msg, int value, int bits)
{
	if (msg->maxsize - msg->cursize < 4)
	{
		msg->overflowed = 1;
		return;
	}
	int bit = msg->bit;
	for (int i = 0; i < bits; ++i)
	{
		if ((bit & 7) == 0)
		{
			bit = msg->cursize * 8;
			msg->data[msg->cursize] = 0;
			++msg->cursize;
		}
		if (value & 1)
			msg->data[bit >> 3] |= (unsigned char)(1 << (bit & 7));
		++bit;
		value >>= 1;
	}
	msg->bit = bit;
}

static void MSG_WriteBitInline(msg_t *msg, bool set)
{
	if (msg->cursize >= msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	int bit = msg->bit;
	if ((bit & 7) == 0)
	{
		bit = msg->cursize * 8;
		msg->data[msg->cursize] = 0;
		++msg->cursize;
	}
	if (set)
		msg->data[bit >> 3] |= (unsigned char)(1 << (bit & 7));
	msg->bit = bit + 1;
}

// 1405EB2A0  demo/demo_playback.cpp:6712 (without the Demo_Printf traces; it inlines MSG_ReadEntityIndex(msg, 10),
// the clip writes and Dvar_GetInt(demo_client), whose value the Store's MSG_ReadDeltaEntity no longer takes).
// Merges the recorded frame's entities into the parse-entity ring like CL_ParsePacketEntities, keeping a copy of each
// in demo.snapshot.ent[] and its client mask in demo.snapshot.entClientMask[], and, while a clip is being recorded,
// writes each entity to it again. The entity number from the file indexes demo.snapshot.ent[1024],
// demo.snapshot.entClientMask[1024] and cl->entityBaselines[1024], kept below 0x3FF only by an assert on the server:
// +1 and +4-bit steps pass over the 0x3FF terminator, and a read past the end gives -1, so a crafted theater file
// writes entity states and masks past (or before) those arrays (records/bugs.tsv B0150). The enhanced build rejects it.
int Demo_ReadPacketEntities(LocalClientNum_t localClientNum, msg_t *msg, int time, int deltaNum)
{
	int oldindex = 0;
	int numVisibleEntities = 0;
	const int numEntities = MSG_ReadBits(msg, 11);
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	(void)Dvar_GetInt(demo_client);
	const int oldframeEntityBase = demo.prevNumParsedEntities;
	const int oldframeEntityCount = (cl->parseEntitiesIndex - oldframeEntityBase) % cl->numParseEntities;
	demo.prevNumParsedEntities = cl->parseEntitiesIndex;
	demo.snapshot.prevNumEntities = numEntities;
	int oldnum = deltaNum < 0 ? 9999 : cl->parseEntitiesBuf[oldframeEntityBase % cl->numParseEntities].number;
	msg->lastEntityRef = -1;  // MSG_ClearLastReferencedEntity
	if (Demo_IsRecordingClip())
	{
		MSG_WriteBitsInline(&demo.playback->clipRecordingMsg, numEntities, 11);
		demo.playback->clipRecordingMsg.lastEntityRef = -1;
	}

	while (!msg->overflowed)
	{
		// MSG_ReadEntityIndex(msg, 10), inlined
		int newnum;
		if (MSG_ReadBit(msg))
		{
			newnum = ++msg->lastEntityRef;
		}
		else if (!MSG_ReadBit(msg))
		{
			msg->lastEntityRef += MSG_ReadBits(msg, 4);
			newnum = msg->lastEntityRef;
		}
		else
		{
			newnum = MSG_ReadBits(msg, 10);
			msg->lastEntityRef = newnum;
		}
		if (newnum == 0x3FF)
			break;

		if (oldnum < newnum)
		{
			// entities the file left out of this frame: unchanged
			do
			{
				cl->parseEntitiesBuf[cl->parseEntitiesIndex % cl->numParseEntities] =
					cl->parseEntitiesBuf[(oldframeEntityBase + oldindex) % cl->numParseEntities];
				++numVisibleEntities;
				++cl->parseEntitiesIndex;
				++oldindex;
				oldnum = oldindex < oldframeEntityCount
				             ? cl->parseEntitiesBuf[(oldframeEntityBase + oldindex) % cl->numParseEntities].number
				             : 9999;
			} while (oldnum < newnum);
		}
		const entityState_s *from;
		if (oldnum == newnum)
		{
			if (demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip)
				from = &demo.snapshot.ent[newnum];
			else
				from = &cl->parseEntitiesBuf[(oldframeEntityBase + oldindex) % cl->numParseEntities];
		}
		else
		{
			from = &cl->entityBaselines[newnum];
			if (Demo_IsRecordingClip())
				demo_defaultSnapInfo.fromBaseline = true;
		}
		entityState_s *to = &cl->parseEntitiesBuf[cl->parseEntitiesIndex % cl->numParseEntities];
		const int removed = MSG_ReadDeltaEntity(msg, time, from, to, newnum);
		const int hasClientMask = MSG_ReadBit(msg);
		if (Demo_IsRecordingClip())
		{
			MSG_WriteEntity(&demo_defaultSnapInfo, &demo.playback->clipRecordingMsg, 0, 0, time, from,
			                removed ? 0 : to, DELTA_FLAGS_FORCE);
			demo_defaultSnapInfo.fromBaseline = false;
		}
		if (!removed)
		{
			demo.snapshot.ent[newnum] = *to;
			if (demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip)
				Demo_AdjustTimeForEntityState(time, demo.playback->clipServerTime, to);
		}
		else
		{
			demo.snapshot.ent[newnum] = demo_defaultEntityState;
		}
		if (hasClientMask)
			demo.snapshot.entClientMask[newnum][0] = MSG_ReadBits(msg, 18);
		else if (removed)
			demo.snapshot.entClientMask[newnum][0] = 0;
		if (Demo_IsRecordingClip())
		{
			if (hasClientMask)
			{
				MSG_WriteBitInline(&demo.playback->clipRecordingMsg, true);
				MSG_WriteBitsInline(&demo.playback->clipRecordingMsg, demo.snapshot.entClientMask[newnum][0], 18);
			}
			else
			{
				MSG_WriteBitInline(&demo.playback->clipRecordingMsg, false);
			}
		}
		if (!removed)
		{
			++numVisibleEntities;
			++cl->parseEntitiesIndex;
		}
		if (oldnum == newnum)
		{
			++oldindex;
			oldnum = oldindex < oldframeEntityCount
			             ? cl->parseEntitiesBuf[(oldframeEntityBase + oldindex) % cl->numParseEntities].number
			             : 9999;
		}
	}
	if (Demo_IsRecordingClip())
		MSG_WriteEntityIndex(&demo_defaultSnapInfo, &demo.playback->clipRecordingMsg, 0x3FF, 10);
	if (oldnum != 9999)
	{
		// the old frame's entities after the last the file named: unchanged
		int index = oldframeEntityBase + oldindex;
		do
		{
			cl->parseEntitiesBuf[cl->parseEntitiesIndex % cl->numParseEntities] =
				cl->parseEntitiesBuf[index % cl->numParseEntities];
			++index;
			++numVisibleEntities;
			++cl->parseEntitiesIndex;
		} while (index - oldframeEntityBase < oldframeEntityCount &&
		         cl->parseEntitiesBuf[index % cl->numParseEntities].number != 9999);
	}
	return numVisibleEntities;
}

// Whether the film being played is itself a clip someone saved (demoHeader.isDemoClip).
static bool Demo_IsPlayingDemoClip()
{
	return demo.state == DEMO_STATE_PLAYING && demo.header.isDemoClip;
}

static void MSG_WriteByteInline(msg_t *msg, int c)
{
	if (msg->cursize >= msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	msg->data[msg->cursize] = (unsigned char)c;
	++msg->cursize;
}

static void MSG_WriteLongInline(msg_t *msg, int c)
{
	int newsize = msg->cursize + 4;
	if (newsize > msg->maxsize)
	{
		msg->overflowed = 1;
		return;
	}
	*(int *)&msg->data[msg->cursize] = BigLong(c);
	msg->cursize = newsize;
}

// 009151A0  demo/demo_playback.cpp:7531 (inlined in the Store build)
static void Demo_ParseClientPackets(msg_t *msg)  // B0165: -1 past the end continues the list
{
	while (MSG_ReadBit(msg))
	{
		MSG_ReadBits(msg, 5);
		while (MSG_ReadBit(msg))
		{
			MSG_ReadLong(msg);
			MSG_ReadBit(msg);
		}
	}
}

// 1405ED3D0  demo/demo_playback.cpp:7601 (without the Demo_Printf traces and the profile records). Reads one
// recorded snapshot: its header, match state, player states, entities, clients and actors, glass, the extra network
// profile data, the spawn debug buffer and the custom information, writing the same snapshot to the clip being
// recorded, then commits it to cl as CL_ParseSnapshot does. The spawn debug buffer's length comes from the file and
// is not checked against demo.spawnDebugBuffer's 16384 bytes (records/bugs.tsv B0149).
void Demo_ParseSnapshot(LocalClientNum_t localClientNum, msg_t *msg)
{
	T6_STATIC clSnapshot_t newSnap T6_AT("Demo_ParseSnapshot", "newSnap");

	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	clientConnection_t *clc = CL_GetLocalClientConnection(localClientNum);
	if (!(demo.state == DEMO_STATE_PLAYING && demo.playbackInited && demo.playback->clipState == DEMO_CLIP_PREVIEW))
		memcpy(&demo.playback->prevSnapshot, &demo.snapshot, sizeof(demoSnapshotData));
	svs.mapCenter[0] = cls.mapCenter[0];
	svs.mapCenter[1] = cls.mapCenter[1];
	svs.mapCenter[2] = cls.mapCenter[2];
	SV_SetServerStaticHeader();

	memset(&newSnap, 0, sizeof(newSnap));
	newSnap.serverCommandNum = clc->serverCommandSequence;
	newSnap.serverTime = MSG_ReadLong(msg);
	newSnap.physicsTime = MSG_ReadLong(msg);
	newSnap.messageNum = clc->serverMessageSequence;
	int deltaNum = MSG_ReadByte(msg);
	if (!deltaNum)
		newSnap.deltaNum = -1;
	else
		newSnap.deltaNum = newSnap.messageNum - deltaNum;
	newSnap.snapFlags = MSG_ReadByte(msg);
	demo.snapshot.messageNum = newSnap.messageNum;
	demo.snapshot.serverCommandNum = newSnap.serverCommandNum;
	demo.snapshot.serverTime = newSnap.serverTime;
	demo.snapshot.physicsTime = newSnap.physicsTime;
	demo.snapshot.snapFlags = newSnap.snapFlags;
	if (Demo_IsPlayingDemoClip())
	{
		demo.playback->originalFilmTime = newSnap.serverTime;
		demo.playback->clipServerTime += 100;
	}
	if (Demo_IsRecordingClip())
	{
		msg_t *clip = &demo.playback->clipRecordingMsg;
		MSG_WriteByteInline(clip, 12);  // svc_snapshot
		MSG_WriteLongInline(clip, newSnap.serverTime);
		MSG_WriteLongInline(clip, newSnap.physicsTime);
		MSG_WriteByteInline(clip, deltaNum);
		MSG_WriteByteInline(clip, newSnap.snapFlags);
	}

	newSnap.valid = 1;
	Demo_ReadMatchState(localClientNum, msg, newSnap.serverTime);
	newSnap.parseMatchStateIndex = cl->parseMatchStateIndex - 1;
	newSnap.ps = Demo_ReadPlayerStates(localClientNum, msg, newSnap.serverTime);
	newSnap.numEntities = Demo_ReadPacketEntities(localClientNum, msg, newSnap.serverTime, newSnap.deltaNum);
	newSnap.parseEntitiesIndex = cl->parseEntitiesIndex - newSnap.numEntities;
	newSnap.numClients = Demo_ReadPacketClients(localClientNum, msg, newSnap.serverTime, newSnap.deltaNum);
	newSnap.parseClientsIndex = cl->parseClientsIndex - newSnap.numClients;
	newSnap.numActors = Demo_ReadPacketActors(localClientNum, msg, newSnap.serverTime, newSnap.deltaNum);
	newSnap.parseActorsIndex = cl->parseActorsIndex - newSnap.numActors;
	if (clGlasses)
		GlassesClient_ParseSnapshot(0, localClientNum, msg, false);
	if (demo.header.hasExtraNetworkProfileData)
	{
		// the extra network profile data, read and dropped; every list goes on while MSG_ReadBit is non-zero,
		// which past the end of the message (-1) it always is (records/bugs.tsv B0165)
		if (MSG_ReadBit(msg))
		{
			MSG_ReadLong(msg);
			MSG_ReadLong(msg);
		}
		if (MSG_ReadBit(msg))
			MSG_ReadLong(msg);
		while (MSG_ReadBit(msg))
		{
			MSG_ReadBits(msg, 5);
			MSG_ReadLong(msg);
		}
		while (MSG_ReadBit(msg))
		{
			MSG_ReadBits(msg, 5);
			MSG_ReadShort(msg);
		}
		Demo_ParseClientPackets(msg);
		// the Store's last section has a list of byte and short pairs after the server's long
		while (MSG_ReadBit(msg))
		{
			MSG_ReadBits(msg, 5);
			MSG_ReadLong(msg);
			int count = MSG_ReadShort(msg);
			for (int i = 0; i < count; ++i)
			{
				// MSG_ReadByte, inlined, its value unused
				if (msg->readcount < msg->cursize + msg->splitSize)
					++msg->readcount;
				else
					msg->overflowed = 1;
				MSG_ReadShort(msg);
			}
		}
	}
	if (MSG_ReadBit(msg))
	{
		demo.spawnDebugBufferPos = MSG_ReadShort(msg);  // B0149: no bound against the 16384-byte buffer
		MSG_ReadData(msg, demo.spawnDebugBuffer, demo.spawnDebugBufferPos);
		if (MSG_ReadBit(msg))
			Com_Error(ERR_DROP, "End of spawn debug buffer not found. This is terminal.");
	}
	else
	{
		demo.spawnDebugBufferPos = 0;
	}
	bool hasCustomInformation = MSG_ReadBit(msg) != 0;
	if (hasCustomInformation)
		Demo_ReadCustomSnapshotInformation(localClientNum, msg);

	if (Demo_IsRecordingClip())
	{
		msg_t *clip = &demo.playback->clipRecordingMsg;
		if (clGlasses)
			GlassCl_WriteDemoSnapshot(0, clip);
		if (demo.header.hasExtraNetworkProfileData)
		{
			// none of the profile data's six sections
			for (int i = 0; i < 6; ++i)
				MSG_WriteBitInline(clip, false);
		}
		MSG_WriteBitInline(clip, false);  // no spawn debug buffer
		if (hasCustomInformation)
		{
			MSG_WriteBitInline(clip, true);
			Demo_WriteCustomSnapshotInformation(localClientNum, clip);
		}
		else
		{
			MSG_WriteBitInline(clip, false);
		}
		MSG_WriteByteInline(clip, 14);  // svc_EOF
	}

	// SV_GetServerStaticHeader, inlined
	svs.nextCachedSnapshotFrames = svsHeader.nextCachedSnapshotFrames;
	svs.nextCachedSnapshotMatchStates = svsHeader.nextCachedSnapshotMatchStates;
	svs.nextCachedSnapshotEntities = svsHeader.nextCachedSnapshotEntities;
	svs.nextCachedSnapshotClients = svsHeader.nextCachedSnapshotClients;
	svs.nextCachedSnapshotActors = svsHeader.nextCachedSnapshotActors;
	svs.archivedEntityCount = svsHeader.archivedEntityCount;

	if (Demo_IsPlayingDemoClip())
	{
		newSnap.serverTime = demo.playback->clipServerTime;
		newSnap.physicsTime = demo.playback->clipServerTime;
	}
	else if (Demo_ShouldGenerateKeyFrameSnapshot(localClientNum, newSnap.serverTime))
	{
		Demo_GenerateKeyFrameSnapshot(localClientNum, &demo.snapshot);
	}
	Demo_SetupPlaybackForClient(localClientNum, &newSnap.ps);

	// the snapshots between the last one and this one are lost
	int oldMessageNum = cl->snap.messageNum + 1;
	if (newSnap.messageNum - oldMessageNum >= cl->packetBackupCount)
		oldMessageNum = newSnap.messageNum - cl->packetBackupCount + 1;
	for (; oldMessageNum < newSnap.messageNum; ++oldMessageNum)
		cl->snapshots[oldMessageNum & cl->packetBackupMask].valid = 0;
	cl->snap = newSnap;
	cl->snap.ping = 999;
	cl->snapshots[cl->snap.messageNum & cl->packetBackupMask] = cl->snap;
	cl->newSnapshots = 1;
	cl->snapServerTime = newSnap.serverTime;
}

extern int msgInit __asm__("t6s@qcommon/msg.cpp@@msgInit");
extern "C" void MSG_InitHuffman();
T6_STATIC demoFileBuffer_t s_demoFileBuffer T6_AT("", "s_demoFileBuffer");  // name made up

// 006CB110  qcommon/msg.cpp (inlined in the Store build)
static void MSG_InitInline(msg_t *buf, unsigned char *data, int length)
{
	if (!msgInit)
		MSG_InitHuffman();
	memset(buf, 0, sizeof(*buf));
	buf->data = data;
	buf->maxsize = length;
}

// 1405DF380  demo/demo_playback.cpp (Demo_Load, without its Demo_Printf). Reads the film's next compressed block,
// from the clip being previewed or from the film in memory (the server's Demo_Read, inlined: no end-of-file check),
// and expands it into demo.msg. Neither size from the file is checked: the compressed one goes straight to memcpy
// into the 64 KB demo.memBlock.compressedMsgBuf and the expanded one is Com_DecompressWithZLib's output room in
// the 64 KB msgBuf0, and the reads run past the end of the file (records/bugs.tsv B0167).
void Demo_Load()
{
	int bytesRead = 0;
	memset(demo.memBlock.compressedMsgBuf, 0, sizeof(demo.memBlock.compressedMsgBuf));
	MSG_InitInline(&demo.msg, demo.msgBuf0, sizeof(demo.msgBuf0));
	if (demo.playbackInited && demo.playback->clipState == DEMO_CLIP_PREVIEW)
	{
		demoPlayback *playback = demo.playback;
		demo.memBlock.compressedSize = *(int *)&playback->mainClipRecordingBuf[playback->clipPreviewBufferIndex];
		playback->clipPreviewBufferIndex += 4;
		playback = demo.playback;
		demo.memBlock.uncompressedSize = *(int *)&playback->mainClipRecordingBuf[playback->clipPreviewBufferIndex];
		playback->clipPreviewBufferIndex += 4;
		memcpy(demo.memBlock.compressedMsgBuf, &demo.playback->mainClipRecordingBuf[demo.playback->clipPreviewBufferIndex],
			demo.memBlock.compressedSize);
		demo.playback->clipPreviewBufferIndex += demo.memBlock.compressedSize;
	}
	else
	{
		unsigned char *buffer = s_demoFileBuffer.buffer;
		int pos = s_demoFileBuffer.readPos;
		do
		{
			bytesRead += 4;
			demo.memBlock.compressedSize = *(int *)&buffer[pos];
			pos += 4;
			s_demoFileBuffer.readPos = pos;
		} while (!demo.memBlock.compressedSize);
		int compressedSize = demo.memBlock.compressedSize;
		demo.memBlock.uncompressedSize = *(int *)&buffer[pos];
		pos += 4;
		s_demoFileBuffer.readPos = pos;
		memcpy(demo.memBlock.compressedMsgBuf, &buffer[pos], compressedSize);
		s_demoFileBuffer.readPos = pos + compressedSize;
		__atomic_fetch_add(&demo.totalSize, compressedSize + 4 + bytesRead, __ATOMIC_SEQ_CST);
	}
	demo.msg.cursize = Com_DecompressWithZLib(demo.memBlock.compressedMsgBuf, demo.memBlock.compressedSize,
		demo.msgBuf0, demo.memBlock.uncompressedSize);
	demo.msg.data = demo.msgBuf0;
}

// 1405EE2A0  demo/demo_playback.cpp (Demo_ReadFooter, without its Demo_Printf). Reads the footer at the end of the
// film in memory: its size and version, then a compressed block (as Demo_Load reads one) expanded into msgBuf1, and
// from that the footer's times, tagged players, names, connected players, bookmarks and helicopter patches. The
// Store has no footer file of its own: with no handle it builds the server's file name and reads the same buffer.
// Nothing from the file is checked: the footer size picks where to read without a bound, the block's sizes go to
// memcpy and the decompressor as Demo_Load's do, and the four counts fill arrays of 30, 50, 2500 and 32 (the last
// also copied into heli_height_lock_patches) without a limit (records/bugs.tsv B0168).
bool Demo_ReadFooter(char *name, int handle)
{
	if (!handle)
		va("%s.demo", name);
	unsigned char *buffer = s_demoFileBuffer.buffer;
	int end = s_demoFileBuffer.size;
	int pos = end - 8;
	s_demoFileBuffer.readPos = pos;
	int numBytesToRead = *(int *)&buffer[pos];
	s_demoFileBuffer.readPos = pos + 4;
	int versionEnd = *(int *)&buffer[pos + 4];
	s_demoFileBuffer.readPos = pos + 8;
	if (versionEnd != demo.header.version)
	{
		if (handle)
		{
			Com_Error(ERR_DROP, "EXE_ERR_INVALID_DEMO_FILE");
			return false;
		}
		s_demoFileBuffer.readPos = 0;
		return false;
	}
	int start = end - numBytesToRead;
	s_demoFileBuffer.readPos = start - 8;
	int compressedSize = *(int *)&buffer[start - 8];
	s_demoFileBuffer.readPos = start - 4;
	demo.memBlock.compressedSize = compressedSize;
	demo.memBlock.uncompressedSize = *(int *)&buffer[start - 4];
	s_demoFileBuffer.readPos = start;
	memcpy(demo.memBlock.compressedMsgBuf, &buffer[start], compressedSize);
	s_demoFileBuffer.readPos = start + compressedSize;
	memset(demo.msgBuf1, 0, sizeof(demo.msgBuf1));
	msg_t msg;
	MSG_InitInline(&msg, demo.msgBuf1, sizeof(demo.msgBuf1));
	msg.cursize = Com_DecompressWithZLib(demo.memBlock.compressedMsgBuf, demo.memBlock.compressedSize, demo.msgBuf1,
		demo.memBlock.uncompressedSize);

	demoFooter *footer = &demo.footer;
	footer->version = MSG_ReadLong(&msg);
	if (footer->version != demo.header.version)
	{
		if (handle)
		{
			Com_Error(ERR_DROP, "EXE_ERR_INVALID_DEMO_FILE");
			return false;
		}
		s_demoFileBuffer.readPos = 0;
		return false;
	}
	footer->startTime = MSG_ReadLong(&msg);
	footer->endTime = MSG_ReadLong(&msg);
	footer->info.taggedPlayers.count = MSG_ReadLong(&msg);
	for (int i = 0; i < footer->info.taggedPlayers.count; ++i)
		footer->info.taggedPlayers.playerIndex[i] = MSG_ReadLong(&msg);  // B0168: count is not checked against 30
	MSG_ReadString(&msg, footer->info.gameType, sizeof(footer->info.gameType));
	MSG_ReadString(&msg, footer->info.mapName, sizeof(footer->info.mapName));
	MSG_ReadString(&msg, footer->info.zmGameModeGroup, sizeof(footer->info.zmGameModeGroup));
	MSG_ReadString(&msg, footer->info.zmMapStartLoc, sizeof(footer->info.zmMapStartLoc));
	MSG_ReadString(&msg, footer->info.authorName, sizeof(footer->info.authorName));
	MSG_ReadString(&msg, footer->info.name, sizeof(footer->info.name));
	footer->info.isModifiedName = MSG_ReadBit(&msg) != 0;
	MSG_ReadString(&msg, footer->info.description, sizeof(footer->info.description));
	footer->info.isModifiedDescription = MSG_ReadBit(&msg) != 0;
	footer->info.createTime = MSG_ReadLong(&msg);
	footer->numConnectedPlayers = MSG_ReadLong(&msg);
	for (int i = 0; i < footer->numConnectedPlayers; ++i)  // B0168: not checked against 50
	{
		demoConnectedPlayers *player = &footer->connectedPlayers[i];
		player->playerIndex = (unsigned char)MSG_ReadByte(&msg);
		player->clientNum = (ClientNum_t)MSG_ReadByte(&msg);
		player->xuid = MSG_ReadInt64(&msg);
		player->connectTime = MSG_ReadLong(&msg);
		player->disconnectTime = MSG_ReadLong(&msg);
		player->assignedTeam = MSG_ReadByte(&msg);
		player->assignedFFATeam = MSG_ReadByte(&msg);
	}
	footer->numDefaultBookmarks = MSG_ReadLong(&msg);
	for (int i = 0; i < footer->numDefaultBookmarks; ++i)  // B0168: not checked against 2500
	{
		demoDefaultBookmark *bookmark = &footer->defaultBookmarks[i];
		bookmark->type = MSG_ReadByte(&msg);
		bookmark->time = MSG_ReadLong(&msg);
		bookmark->clientNum1 = MSG_ReadByte(&msg);
		bookmark->clientNum2 = MSG_ReadByte(&msg);
		bookmark->entityNumber = MSG_ReadLong(&msg);
		bookmark->eType = MSG_ReadShort(&msg);
		bookmark->roundNumber = MSG_ReadByte(&msg);
		bookmark->entBirthTime = MSG_ReadLong(&msg);
		bookmark->overrideEntityCamera = MSG_ReadBit(&msg) != 0;
		bookmark->scoreEventPriority = MSG_ReadByte(&msg);
	}
	footer->numHeliPatches = MSG_ReadLong(&msg);
	for (int i = 0; i < footer->numHeliPatches; ++i)  // B0168: not checked against 32
	{
		demoHeliPatches *patch = &footer->heliPatches[i];
		patch->brushmodel = MSG_ReadLong(&msg);
		patch->origin.v[0] = MSG_ReadFloat(&msg);
		patch->origin.v[1] = MSG_ReadFloat(&msg);
		patch->origin.v[2] = MSG_ReadFloat(&msg);
		patch->targetname = (unsigned short)MSG_ReadShort(&msg);
		patch->enabled = MSG_ReadBit(&msg) != 0;
	}
	num_heli_height_lock_patches = footer->numHeliPatches;
	if (footer->numHeliPatches > 0)
		memcpy(heli_height_lock_patches, footer->heliPatches, (size_t)(unsigned)footer->numHeliPatches * sizeof(demoHeliPatches));
	if (!handle)
		s_demoFileBuffer.readPos = 0;
	return true;
}

// 009107D0  demo/demo_playback.cpp:1296 Demo_SwitchPlayerInternal(localClientNum, false, -1, false), as the Store
// inlines it into Demo_ReadPacketClients: follow the next player who is in the game. The loop runs over the film's
// header.maxClients and reads demo.snapshot.client[] and ps[] for each (18 of them; records/bugs.tsv B0169).
static void Demo_SwitchToNextPlayer(LocalClientNum_t localClientNum)
{
	int current = Dvar_GetInt(demo_client);
	int next = current;
	int maxClients = demo.header.maxClients;
	if (maxClients <= 0)
		return;
	for (int i = 0; i < maxClients; ++i)
	{
		++next;
		if (next >= maxClients)
			next = 0;
		else if (next < 0)
			next = maxClients - 1;
		if (demo.snapshot.client[next].clientIndex >= 0 && demo.snapshot.ps[next].commandTime &&
		    demo.snapshot.ps[next].clientNum == next && current != next)
		{
			Demo_SetupForPlayerSwitch(localClientNum);
			Dvar_SetIntFromSource(demo_client, next, DVAR_SOURCE_INTERNAL);
			break;
		}
	}
	if (current != next)
	{
		// Demo_SetWorldFogSnapTransition, inlined: cg_t.refdef.worldFogSnapTransition (refdef_t has no Store
		// layout here yet)
		*((unsigned char *)cgArray + 0x6472C) = 1;
	}
}

// 1405EC1F0  demo/demo_playback.cpp:7043 (Demo_ReadPacketClients, without its Demo_Printf; it inlines
// MSG_ReadEntityIndex(msg, 5), the clip writes, Dvar_GetInt(demo_client), Demo_GetClipState and the removal path's
// MSG_WriteDeltaClient). Merges the recorded frame's client states into the parse-client ring like
// CL_ParsePacketEntities does entities, keeping a copy of each in demo.snapshot.client[]; when the client being
// followed leaves, it switches to a live one or the next. The client number from the file indexes
// demo.snapshot.client[18] unchecked: five bits give up to 31, and the one-bit step adds one to the last number with
// no end at all, so a crafted film writes client states past the array (records/bugs.tsv B0170).
int Demo_ReadPacketClients(LocalClientNum_t localClientNum, msg_t *msg, int time, int deltaNum)
{
	int oldindex = 0;
	const int numClients = MSG_ReadBits(msg, 5);
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const int followedClient = Dvar_GetInt(demo_client);
	const int oldframeClientBase = demo.prevNumParsedClients;
	const int oldframeClientCount = (cl->parseClientsIndex - oldframeClientBase) % cl->numParseClients;
	demo.prevNumParsedClients = cl->parseClientsIndex;
	demo.snapshot.prevNumClients = numClients;
	int oldnum = deltaNum < 0 ? 9999 : cl->parseClientsBuf[oldframeClientBase % cl->numParseClients].clientIndex;
	if (Demo_IsRecordingClip())
	{
		MSG_WriteBitsInline(&demo.playback->clipRecordingMsg, numClients, 5);
		demo.playback->clipRecordingMsg.lastEntityRef = -1;
	}
	msg->lastEntityRef = -1;  // MSG_ClearLastReferencedEntity

	while (!msg->overflowed && MSG_ReadBit(msg))
	{
		// MSG_ReadEntityIndex(msg, 5), inlined
		int newnum;
		if (MSG_ReadBit(msg))
			newnum = ++msg->lastEntityRef;
		else
			newnum = msg->lastEntityRef = MSG_ReadBits(msg, 5);

		if (oldnum < newnum)
		{
			// clients the file left out of this frame: unchanged
			do
			{
				cl->parseClientsBuf[cl->parseClientsIndex % cl->numParseClients] =
					cl->parseClientsBuf[(oldframeClientBase + oldindex) % cl->numParseClients];
				++oldindex;
				++cl->parseClientsIndex;
				oldnum = oldindex < oldframeClientCount
				             ? cl->parseClientsBuf[(oldframeClientBase + oldindex) % cl->numParseClients].clientIndex
				             : 9999;
			} while (oldnum < newnum);
		}
		const clientState_s *from =
			oldnum == newnum ? &cl->parseClientsBuf[(oldframeClientBase + oldindex) % cl->numParseClients] : 0;
		clientState_s *to = &cl->parseClientsBuf[cl->parseClientsIndex % cl->numParseClients];
		const int removed = MSG_ReadDeltaClient(msg, time, from, to, newnum);
		if (Demo_IsRecordingClip())
		{
			if (!removed)
			{
				MSG_WriteDeltaClient(&demo_defaultSnapInfo, &demo.playback->clipRecordingMsg, time, from, to, 1);
			}
			else
			{
				// MSG_WriteDeltaClient(.., from, NULL, 1), inlined: its field lists are looked up and not used
				msg_t *clip = &demo.playback->clipRecordingMsg;
				MSG_GetNetFieldList(NET_FIELD_TYPE_CLIENT_STATE, demo_defaultSnapInfo.demoSnapshot);
				MSG_GetNetFieldList(NET_FIELD_TYPE_CLIENT_STATE, demo_defaultSnapInfo.demoSnapshot);
				clientState_s none;
				if (!from)
				{
					memset(&none, 0, sizeof(none));
					from = &none;
				}
				MSG_WriteEntityRemoval(&demo_defaultSnapInfo, clip, (unsigned char *)from, 5, true);
			}
		}
		if (!removed)
		{
			demo.snapshot.client[newnum] = *to;  // B0170: newnum is not checked against 18
			++cl->parseClientsIndex;
		}
		else
		{
			if (!Demo_IsPlayingDemoClip() && !Demo_IsClipPreviewRunning() &&
			    followedClient == demo.snapshot.client[newnum].clientIndex &&
			    !Demo_SwitchPlayerInternal(localClientNum, false, -1, true))
				Demo_SwitchToNextPlayer(localClientNum);
			demo.snapshot.client[newnum] = demo_defaultClientState;
		}
		if (oldnum == newnum)
		{
			++oldindex;
			oldnum = oldindex < oldframeClientCount
			             ? cl->parseClientsBuf[(oldframeClientBase + oldindex) % cl->numParseClients].clientIndex
			             : 9999;
		}
	}
	if (Demo_IsRecordingClip())
		MSG_WriteBitInline(&demo.playback->clipRecordingMsg, false);
	if (oldnum != 9999)
	{
		// the old frame's clients after the last the file named: unchanged
		int index = oldframeClientBase + oldindex;
		do
		{
			cl->parseClientsBuf[cl->parseClientsIndex % cl->numParseClients] =
				cl->parseClientsBuf[index % cl->numParseClients];
			++index;
			++cl->parseClientsIndex;
		} while (index - oldframeClientBase < oldframeClientCount &&
		         cl->parseClientsBuf[index % cl->numParseClients].clientIndex != 9999);
	}
	return numClients;
}

static void MSG_WriteLongInline(msg_t *msg, int c);

// 1405ECB80  demo/demo_playback.cpp:7129 (Demo_ReadPacketActors, without its Demo_Printf; it inlines
// MSG_ReadEntityIndex(msg, 5), the clip writes and the removal path's MSG_WriteDeltaActor). Merges the recorded
// frame's actor states into the parse-actor ring, keeping a copy of each in demo.snapshot.actor[]. An actor the old
// frame lacks is read against an all-zero state. The actor number from the file indexes demo.snapshot.actor[32]
// unchecked: the one-bit step adds one to the last number with no end and a read past the end of the message gives
// -1, so a crafted film writes actor states past (or before) the array (records/bugs.tsv B0171).
int Demo_ReadPacketActors(LocalClientNum_t localClientNum, msg_t *msg, int time, int deltaNum)
{
	int oldindex = 0;
	const int numActors = MSG_ReadLong(msg);
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	const int oldframeActorBase = demo.prevNumParsedActors;
	const int oldframeActorCount = (cl->parseActorsIndex - oldframeActorBase) % cl->numParseActors;
	demo.prevNumParsedActors = cl->parseActorsIndex;
	int oldnum;
	if (deltaNum < 0 || oldframeActorCount <= 0)
		oldnum = 9999;
	else
		oldnum = cl->parseActorsBuf[oldframeActorBase % cl->numParseActors].actorIndex;
	demo.snapshot.prevNumActors = numActors;
	msg->lastEntityRef = -1;  // MSG_ClearLastReferencedEntity
	if (Demo_IsRecordingClip())
	{
		MSG_WriteLongInline(&demo.playback->clipRecordingMsg, numActors);
		demo.playback->clipRecordingMsg.lastEntityRef = -1;
	}

	while (!msg->overflowed && MSG_ReadBit(msg))
	{
		// MSG_ReadEntityIndex(msg, 5), inlined
		int newnum;
		if (MSG_ReadBit(msg))
			newnum = ++msg->lastEntityRef;
		else
			newnum = msg->lastEntityRef = MSG_ReadBits(msg, 5);

		if (oldnum < newnum)
		{
			// actors the file left out of this frame: unchanged
			do
			{
				cl->parseActorsBuf[cl->parseActorsIndex % cl->numParseActors] =
					cl->parseActorsBuf[(oldframeActorBase + oldindex) % cl->numParseActors];
				++oldindex;
				++cl->parseActorsIndex;
				oldnum = oldindex < oldframeActorCount
				             ? cl->parseActorsBuf[(oldframeActorBase + oldindex) % cl->numParseActors].actorIndex
				             : 9999;
			} while (oldnum < newnum);
		}
		actorState_s none;
		const actorState_s *from;
		if (oldnum == newnum)
		{
			from = &cl->parseActorsBuf[(oldframeActorBase + oldindex) % cl->numParseActors];
		}
		else
		{
			memset(&none, 0, sizeof(none));
			from = &none;
			if (Demo_IsRecordingClip())
				demo_defaultSnapInfo.fromBaseline = true;
		}
		actorState_s *to = &cl->parseActorsBuf[cl->parseActorsIndex % cl->numParseActors];
		const int removed = MSG_ReadDeltaActor(msg, time, from, to, newnum);
		if (Demo_IsRecordingClip())
		{
			msg_t *clip = &demo.playback->clipRecordingMsg;
			if (!removed)
			{
				MSG_WriteDeltaActor(&demo_defaultSnapInfo, clip, time, from, to, 1);
			}
			else
			{
				// MSG_WriteDeltaActor(.., from, NULL, 1), inlined: its field lists are looked up and not used
				MSG_GetNetFieldList(NET_FIELD_TYPE_ACTORSTATE, demo_defaultSnapInfo.demoSnapshot);
				MSG_GetNetFieldList(NET_FIELD_TYPE_ACTORSTATE, demo_defaultSnapInfo.demoSnapshot);
				MSG_WriteEntityRemoval(&demo_defaultSnapInfo, clip, (unsigned char *)from, 5, true);
			}
			demo_defaultSnapInfo.fromBaseline = false;
		}
		if (!removed)
		{
			demo.snapshot.actor[newnum] = *to;  // B0171: newnum is not checked against 32
			++cl->parseActorsIndex;
		}
		else
		{
			demo.snapshot.actor[newnum] = demo_defaultActorState;
		}
		if (oldnum == newnum)
		{
			++oldindex;
			oldnum = oldindex < oldframeActorCount
			             ? cl->parseActorsBuf[(oldframeActorBase + oldindex) % cl->numParseActors].actorIndex
			             : 9999;
		}
	}
	if (Demo_IsRecordingClip())
		MSG_WriteBitInline(&demo.playback->clipRecordingMsg, false);
	if (oldnum != 9999)
	{
		// the old frame's actors after the last the file named: unchanged
		int index = oldframeActorBase + oldindex;
		do
		{
			cl->parseActorsBuf[cl->parseActorsIndex % cl->numParseActors] =
				cl->parseActorsBuf[index % cl->numParseActors];
			++index;
			++cl->parseActorsIndex;
		} while (index - oldframeActorBase < oldframeActorCount &&
		         cl->parseActorsBuf[index % cl->numParseActors].actorIndex != 9999);
	}
	return numActors;
}
#endif
