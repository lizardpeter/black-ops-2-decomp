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
#endif
