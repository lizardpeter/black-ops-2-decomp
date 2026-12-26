// demo/demo_playback.cpp (CoDMPServer_PC: demo_playback.obj)
#ifdef T6_STORE
#include "client/client.h"
#include "client/cl_parse.h"
#include "demo/demo.h"
#include "demo/demo_bits.h"
#include "server/server.h"
#include "universal/dvar.h"

extern const dvar_t *demo_client;
extern SnapshotInfo_s demo_defaultSnapInfo;
extern playerState_s demo_defaultPlayerState;
void MSG_WriteDeltaPlayerstate(SnapshotInfo_s *snapInfo, msg_t *msg, int time, const playerState_s *from,
                               const playerState_s *to);
void Demo_WriteConfigStrings(LocalClientNum_t localClientNum, msg_t *msg);

// MSG_WriteDeltaMatchState and the non-removal paths of MSG_WriteDeltaClient and MSG_WriteDeltaActor,
// all inlined. The Store looks the array and count up separately each time.
static void WriteSnapshotDelta(msg_t *msg, int time, netFieldTypes_t type, const void *from, const void *to)
{
	const NetField *fields = MSG_GetNetFieldList(type, demo_defaultSnapInfo.demoSnapshot)->array;
	const int count = static_cast<int>(MSG_GetNetFieldList(type, demo_defaultSnapInfo.demoSnapshot)->count);
	const bool indexed = type != NET_FIELD_TYPE_MATCHSTATE;
	MSG_WriteDeltaStruct(&demo_defaultSnapInfo, msg, time, static_cast<const unsigned char *>(from),
	                     static_cast<const unsigned char *>(to), 1, count, indexed ? 5 : 0, fields, indexed,
	                     type == NET_FIELD_TYPE_ACTORSTATE ? 3 : 1, false);
}

// 00911CE0  demo/demo_playback.cpp:3351 (Store MP 1405E33B0, ZM 1405E32C0).
void Demo_GenerateUncompressedSnapshot(LocalClientNum_t localClientNum, msg_t *msg, demoSnapshotData *snapshotData,
                                       bool writeAllPlayerStates)
{
	MatchState match = {};
	playerState_s player = demo_defaultPlayerState;
	clientState_s client = {};
	actorState_s actor = {};
	svs.mapCenter[0] = cls.mapCenter[0];
	svs.mapCenter[1] = cls.mapCenter[1];
	svs.mapCenter[2] = cls.mapCenter[2];
	SV_SetServerStaticHeader();

	MSG_WriteBitsInline(msg, 3, 2);
	msg->lastEntityRef = -1;
	MSG_WriteLongInline(msg, snapshotData->messageNum);
	MSG_WriteLongInline(msg, snapshotData->serverCommandNum);
	MSG_WriteByteInline(msg, 12);  // svc_snapshot
	MSG_WriteLongInline(msg, snapshotData->serverTime);
	MSG_WriteLongInline(msg, snapshotData->physicsTime);
	MSG_WriteByteInline(msg, 0);
	MSG_WriteByteInline(msg, (snapshotData->snapFlags & 2) ? 0 : snapshotData->snapFlags);

	msg->lastEntityRef = -1;
	WriteSnapshotDelta(msg, snapshotData->serverTime, NET_FIELD_TYPE_MATCHSTATE, &match, &snapshotData->matchState);
	const int selected = Dvar_GetInt(demo_client);
	for (int i = 0; i < demo.header.maxClients; ++i)  // B0169
	{
		const playerState_s &ps = snapshotData->ps[i];
		const bool present = ps.commandTime != 0 && (writeAllPlayerStates || ps.clientNum == selected);
		MSG_WriteBitInline(msg, present);
		if (present)
			MSG_WriteDeltaPlayerstate(&demo_defaultSnapInfo, msg, snapshotData->serverTime, &player, &ps);
	}

	// B0833: these are counts of occupied slots. Each of the three scans skips holes without a second bound.
	const clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	demo_defaultSnapInfo.fromBaseline = true;
	msg->lastEntityRef = -1;
	MSG_WriteBitsInline(msg, snapshotData->prevNumEntities, 11);
	for (int i = 0, written = 0; written < snapshotData->prevNumEntities; ++i)
	{
		const entityState_s &ent = snapshotData->ent[i];
		if (ent.eType == -1)
			continue;
		MSG_WriteEntity(&demo_defaultSnapInfo, msg, 0, 0, snapshotData->serverTime, &cl->entityBaselines[i],
		                &ent, DELTA_FLAGS_FORCE);
		const int *mask = snapshotData->entClientMask[i];
		const bool hasMask = mask[0] || mask[1];
		MSG_WriteBitInline(msg, hasMask);
		if (hasMask)
			MSG_WriteBitsInline(msg, mask[0], 18);
		++written;
	}
	demo_defaultSnapInfo.fromBaseline = false;
	MSG_WriteEntityIndex(&demo_defaultSnapInfo, msg, 0x3FF, 10);

	msg->lastEntityRef = -1;
	MSG_WriteBitsInline(msg, snapshotData->prevNumClients, 5);
	for (int i = 0, written = 0; written < snapshotData->prevNumClients; ++i)
	{
		const clientState_s &to = snapshotData->client[i];
		if (to.clientIndex < 0)
			continue;
		WriteSnapshotDelta(msg, snapshotData->serverTime, NET_FIELD_TYPE_CLIENT_STATE, &client, &to);
		++written;
	}
	MSG_WriteBitInline(msg, false);

	msg->lastEntityRef = -1;
	MSG_WriteLongInline(msg, snapshotData->prevNumActors);
	demo_defaultSnapInfo.fromBaseline = true;
	for (int i = 0, written = 0; written < snapshotData->prevNumActors; ++i)
	{
		const actorState_s &to = snapshotData->actor[i];
		if (to.actorIndex < 0)
			continue;
		WriteSnapshotDelta(msg, snapshotData->serverTime, NET_FIELD_TYPE_ACTORSTATE, &actor, &to);
		++written;
	}
	demo_defaultSnapInfo.fromBaseline = true;  // B0834: the actor writer leaves it set
	MSG_WriteBitInline(msg, false);
	if (clGlasses)
		GlassCl_WriteDemoSnapshot(0, msg);
	if (demo.header.hasExtraNetworkProfileData)
	{
		for (int i = 0; i < 6; ++i)
			MSG_WriteBitInline(msg, false);
	}
	MSG_WriteBitInline(msg, false);  // no spawn debug buffer
	MSG_WriteBitInline(msg, true);
	Demo_WriteCustomSnapshotInformation(localClientNum, msg);
	Demo_WriteConfigStrings(localClientNum, msg);
	MSG_WriteByteInline(msg, 14);  // svc_EOF

	// SV_GetServerStaticHeader
	svs.nextCachedSnapshotFrames = svsHeader.nextCachedSnapshotFrames;
	svs.nextCachedSnapshotMatchStates = svsHeader.nextCachedSnapshotMatchStates;
	svs.nextCachedSnapshotEntities = svsHeader.nextCachedSnapshotEntities;
	svs.nextCachedSnapshotClients = svsHeader.nextCachedSnapshotClients;
	svs.nextCachedSnapshotActors = svsHeader.nextCachedSnapshotActors;
	svs.archivedEntityCount = svsHeader.archivedEntityCount;
}
#endif
