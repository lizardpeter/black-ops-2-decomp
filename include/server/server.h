// server/: the server's own state. server_t lists its fields up to the last one reconstructed code uses, at the
// server PDB's offsets or the Store revision's (SV_ClearServer's memset of all 0x16090 bytes at the Store MP's sv,
// 14210A6C0, ZM 142108740; G_Spawn's inlined SV_LocateGameData for the fields).
#pragma once

#include "game_mp/g_local_mp.h"
#include "qcommon/qcommon.h"

// sv_snapshot_mp.cpp: the player positions antilag rewinds through, one entry a snapshot round (no pointers: the same
// layout in both builds; SV_SendClientMessages 1403E0DB0 writes time +0, valid +4, flags +0x16, positions +0x28,
// angles +0x100)
struct clientsPositionArchive_t
{
	int time;
	bool valid[18];
	unsigned char flags[18];
	vec3_t positions[18];
	vec3_t angles[18];
};
static_assert(sizeof(clientsPositionArchive_t) == 0x1D8, "clientsPositionArchive_t");
static_assert(__builtin_offsetof(clientsPositionArchive_t, angles) == 0x100, "clientsPositionArchive_t.angles");

// An entity in the collision world, by its number (CoDMPServer_PC's, 0x20 bytes there too)
struct svEntity_s
{
	unsigned short worldSector;
	unsigned short nextEntityInWorldSector;
	unsigned char unknown4[0x20 - 0x4];
};
static_assert(sizeof(svEntity_s) == 0x20, "svEntity_s");

struct server_t
{
	int state;  // serverState_t
	int physicsTime;
	int timeResidual;
	int levelTime;
	bool inFrame;
	bool allowNetPackets;
	int restarting;
	int start_frameTime;
	int checksumFeed;
#ifdef T6_STORE
	unsigned char unknown20[0x1024 - 0x20];  // models ..
	unsigned short configstrings[2805];
	unsigned char unknown260E[0x2610 - 0x260E];
	svEntity_s svEntities[MAX_GENTITIES];
#else
	unsigned char unknown20[0x9E10 - 0x20];  // models ..
#endif
	gentity_t *gentities;
	int gentitySize;
	int num_entities;
	playerState_s *gameClients;
	int gameClientSize;
	actor_t *gameActors;
	int gameActorSize;
	int checksum;
	int skelTimeStamp;
	int skelMemPos;
	int bpsWindow[20];
	int bpsWindowSteps;
	int bpsTotalBytes;
	int bpsMaxBytes;
	int ubpsWindow[20];
	int ubpsTotalBytes;
	// the server's ubpsMaxBytes .. xpmods; the Store revision's are 0x10 bytes fewer and not identified yet
#ifdef T6_STORE
	unsigned char unknownA6F8[0xA820 - 0xA6F8];
#else
	unsigned char unknown9EE8[0xA018 - 0x9EE8];
#endif
	int nextClientsPositionArchive;
	clientsPositionArchive_t clientsPositionArchive[100];
	int securityChecksum[3];
};
#ifdef T6_STORE
static_assert(sizeof(server_t) == 0x16090, "server_t");
static_assert(__builtin_offsetof(server_t, allowNetPackets) == 0x11, "server_t.allowNetPackets");  // SV_RunEventLoop 1403D8010
static_assert(__builtin_offsetof(server_t, configstrings) == 0x1024, "server_t.configstrings");  // Scr_PrecacheShellShock 1402DEC20
static_assert(__builtin_offsetof(server_t, svEntities) == 0x2610, "server_t.svEntities");  // SpectatorThink 140259FBB
static_assert(__builtin_offsetof(server_t, gentities) == 0xA610, "server_t.gentities");
static_assert(__builtin_offsetof(server_t, gameActorSize) == 0xA638, "server_t.gameActorSize");
static_assert(__builtin_offsetof(server_t, bpsTotalBytes) == 0xA69C, "server_t.bpsTotalBytes");  // 1403E0DB0
static_assert(__builtin_offsetof(server_t, ubpsTotalBytes) == 0xA6F4, "server_t.ubpsTotalBytes");
static_assert(__builtin_offsetof(server_t, nextClientsPositionArchive) == 0xA820, "server_t.nextClientsPositionArchive");
#else
static_assert(sizeof(server_t) == 0x15888, "server_t");
static_assert(__builtin_offsetof(server_t, allowNetPackets) == 0x11, "server_t.allowNetPackets");
static_assert(__builtin_offsetof(server_t, gentities) == 0x9E10, "server_t.gentities");
static_assert(__builtin_offsetof(server_t, gameActorSize) == 0x9E28, "server_t.gameActorSize");
static_assert(__builtin_offsetof(server_t, bpsTotalBytes) == 0x9E8C, "server_t.bpsTotalBytes");
static_assert(__builtin_offsetof(server_t, ubpsTotalBytes) == 0x9EE4, "server_t.ubpsTotalBytes");
static_assert(__builtin_offsetof(server_t, nextClientsPositionArchive) == 0xA018, "server_t.nextClientsPositionArchive");
#endif

// server.h: a connection's state, as far as reconstructed code reads it
struct clientHeader_t
{
	int state;  // clientConnectState_t: 1 zombie, 5 active (the states snapshots go to)
	int sendAsActive;
	int deltaMessage;
	int rateDelayed;
	int hasAckedBaselineData;
	int hugeSnapshotSent;
	netchan_t netchan;
	// netchan's prof .. predictedVehicle: not read yet
};

// What a client was sent (0x2A40 bytes in both builds).
struct clientSnapshot_t
{
	unsigned char ps[0x2A08];  // playerState_s
	int entityCount;
	int clientCount;
	int actorCount;
	int matchStateIndex;
	int firstEntityIndex;
	int firstClientIndex;
	int firstActorIndex;
	int messageSent;
	int messageAcked;
	int messageSize;
	int serverTime;
	int physicsTime;
	int timeDelta;
	int baselineSnap;
};
static_assert(sizeof(clientSnapshot_t) == 0x2A40, "clientSnapshot_t");

#ifdef T6_STORE
struct svscmd_info_t
{
	char *cmd;
	int time;
	int type;
};
static_assert(sizeof(svscmd_info_t) == 0x10, "svscmd_info_t");
#endif

// server.h: a client of the server (0x4E100 bytes on the server, 0x4E380 in the Store), as far as reconstructed code
// reads it: at the server PDB's offsets, or the Store revision's (SV_SendClientMessages 1403E0DB0)
struct client_t
{
	clientHeader_t header;
#ifdef T6_STORE
	unsigned char unknownHeader[0x748 - sizeof(clientHeader_t)];
	char userinfo[1024];
	unsigned char unknownB48[0x4B50 - 0xB48];
	svscmd_info_t reliableCommandInfo[128];
	int reliableSequence;
	unsigned char unknown5354[0x535C - 0x5354];
	int messageAcknowledge;
	unsigned char unknown5360[0x53A4 - 0x5360];
#else
	unsigned char unknownHeader[0x5190 - sizeof(clientHeader_t)];
#endif
	int lastClientCommand;
	char lastClientCommandString[1024];
	gentity_t *gentity;
#ifdef T6_STORE
	unsigned char unknown57B0[0x57F0 - 0x57B0];  // name ..
	unsigned int doubleXPGroupMask;
	unsigned int dlcMask;  // name made up: the map packs the player has, bits ItemRestricted tests
	unsigned char unknown57F8[0x580C - 0x57F8];
#else
	unsigned char unknown5598[0x55F0 - 0x5598];  // name ..
#endif
	int nextSnapshotTime;
	int lastSnapshotTime;
#ifdef T6_STORE
	unsigned char unknown5814[0x5818 - 0x5814];
	clientSnapshot_t frames[16];
	int ping;  // SV_DoISuckAsHost 1403D7C70
	unsigned char unknown2FC1C[0x40480 - 0x2FC1C];
	int guid;  // SV_GetGuid 1403D19C0
	unsigned char unknown40484[0x4048C - 0x40484];
#else
	unsigned char unknown55F8[0x40288 - 0x55F8];
#endif
	int bIsTestClient;
#ifdef T6_STORE
	unsigned char unknown40490[0x40498 - 0x40490];
	unsigned char stats[0xC400];             // the player's stats, in stats.ddl's layout
	unsigned char unknown4C898[0x4C9B8 - 0x4C898];
	unsigned char bonusCardsActive[10];      // a bit a bonus card, by custom class
	// a bit a byte of the stats that changed, in words that start at an odd half word (SV_CacheClientStatChange)
	unsigned char modifiedStatBytes[sizeof(stats) / 8];
	unsigned char unknown4E242[0x4E248 - 0x4E242];
	int statsModified;
	unsigned long long statPacketsReceived;  // a bit a packet: all 41 are there at STAT_PACKETS_ALL
	int statsValidated;                      // SV_GetClientStat 1403CA0E0
	unsigned char unknown4E25C[0x4E380 - 0x4E25C];
#else
	unsigned char unknown4028C[0x4E100 - 0x4028C];
#endif
};
#ifdef T6_STORE
static_assert(sizeof(client_t) == 0x4E380, "client_t");
static_assert(__builtin_offsetof(client_t, userinfo) == 0x748, "client_t.userinfo");  // 1403CF230
static_assert(__builtin_offsetof(client_t, reliableCommandInfo) == 0x4B50, "client_t.reliableCommandInfo");
static_assert(__builtin_offsetof(client_t, reliableSequence) == 0x5350, "client_t.reliableSequence");
static_assert(__builtin_offsetof(client_t, messageAcknowledge) == 0x535C, "client_t.messageAcknowledge");  // 140284B8E
static_assert(__builtin_offsetof(client_t, frames) == 0x5818, "client_t.frames");  // 1403DB360
static_assert(__builtin_offsetof(client_t, guid) == 0x40480, "client_t.guid");
static_assert(__builtin_offsetof(client_t, header.netchan) == 0x18, "client_t.header.netchan");
static_assert(__builtin_offsetof(client_t, header.netchan.remoteAddress.type) == 0x30, "client_t netchan type");
static_assert(__builtin_offsetof(client_t, gentity) == 0x57A8, "client_t.gentity");
static_assert(__builtin_offsetof(client_t, doubleXPGroupMask) == 0x57F0, "client_t.doubleXPGroupMask");
static_assert(__builtin_offsetof(client_t, nextSnapshotTime) == 0x580C, "client_t.nextSnapshotTime");
#else
static_assert(sizeof(client_t) == 0x4E100, "client_t");
static_assert(__builtin_offsetof(client_t, gentity) == 0x5594, "client_t.gentity");
static_assert(__builtin_offsetof(client_t, nextSnapshotTime) == 0x55F0, "client_t.nextSnapshotTime");
#endif

struct entityState_s;
struct cachedSnapshot_t;
struct archivedEntity_s;

// server.h: the server's static state, up to clients (0xEB00 bytes on the server). serverSnapshot_t is 0x64 bytes on
// the server and 0xB0 in the Store (SV_BuildClientSnapshot 1403DD170), not laid out yet.
struct serverStatic_t
{
	int clientCount;
	int packetBackupCount;
	int packetBackupMask;
	entityState_s *noDeltaEntities;
	entityState_s *snapshotEntities;
	int numNoDeltaEntities;
	int nextNoDeltaEntity;
	cachedSnapshot_t *cachedSnapshotFrames;
	archivedEntity_s *cachedSnapshotEntities;
#ifdef T6_STORE
	unsigned char snapshots[16][0xB0];
#else
	unsigned char snapshots[16][0x64];
#endif
	int serverSnapshotTimes[16];
	int nextServerSnapshotIndex;
	int baselineCreated;
	int initialized;
	int time;
	int physicsTime;
	int oldestArchiveTime;
	int snapFlagServerBit;
	client_t *clients;
#ifdef T6_STORE
	unsigned char unknownBA0[0xBC0 - 0xBA0];  // actors ..
	int nextSnapshotMatchStates;
	int nextSnapshotEntities;
	int nextSnapshotClients;
	unsigned char unknownBCC[0xC04 - 0xBCC];  // .. cachedSnapshotMatchStates
	int nextCachedSnapshotMatchStates;
	int nextCachedSnapshotEntities;
	int nextCachedSnapshotClients;
	int nextCachedSnapshotActors;
	int nextCachedSnapshotFrames;
	unsigned char unknownC18[0xEFF0 - 0xC18];  // nextArchivedSnapshotFrames .. playerInfos
	vec3_t mapCenter;
	vec3_t mapCenterBoundsMin;
	vec3_t mapCenterBoundsMax;
	int dataSentLastSec;
	int activeEntities;
	int archivedEntityCount;
#endif
	// the rest: not read yet
};
#ifdef T6_STORE
static_assert(__builtin_offsetof(serverStatic_t, serverSnapshotTimes) == 0xB38, "serverStatic_t.serverSnapshotTimes");
static_assert(__builtin_offsetof(serverStatic_t, time) == 0xB84, "serverStatic_t.time");
static_assert(__builtin_offsetof(serverStatic_t, clients) == 0xB98, "serverStatic_t.clients");
// Demo_ParseSnapshot 1405ED3D0's inlined SV_GetServerStaticHeader and its mapCenter copy
static_assert(__builtin_offsetof(serverStatic_t, nextCachedSnapshotMatchStates) == 0xC04, "serverStatic_t (Store)");
static_assert(__builtin_offsetof(serverStatic_t, mapCenter) == 0xEFF0, "serverStatic_t.mapCenter (Store)");
static_assert(__builtin_offsetof(serverStatic_t, archivedEntityCount) == 0xF01C, "serverStatic_t (Store)");

// server/sv_snapshot.cpp: the copy of svs that SV_SetServerStaticHeader takes and SV_GetServerStaticHeader puts back
// (0x100 bytes on the server); only the fields the demo snapshot code reads, at the Store's offsets (svsHeader 142121180).
struct serverStaticHeader_t
{
	unsigned char unknown0[0x10];  // clients, actors
	int time;
	unsigned char unknown14[0x50 - 0x14];  // physicsTime .. snapshotEntities
	int nextCachedSnapshotEntities;
	unsigned char unknown54[0x74 - 0x54];
	int nextCachedSnapshotMatchStates;
	unsigned char unknown78[0x94 - 0x78];
	int nextCachedSnapshotClients;
	unsigned char unknown98[0xB4 - 0x98];
	int nextCachedSnapshotActors;
	unsigned char unknownB8[0xF8 - 0xB8];
	int nextCachedSnapshotFrames;
	int nextArchivedSnapshotFrames;
	int archivedEntityCount;
	// num_entities ..: not read yet
};
static_assert(__builtin_offsetof(serverStaticHeader_t, time) == 0x10, "serverStaticHeader_t.time");
static_assert(__builtin_offsetof(serverStaticHeader_t, nextCachedSnapshotMatchStates) == 0x74, "serverStaticHeader_t");
static_assert(__builtin_offsetof(serverStaticHeader_t, archivedEntityCount) == 0x100, "serverStaticHeader_t");

extern serverStaticHeader_t svsHeader;  // server/sv_snapshot.cpp
void SV_SetServerStaticHeader();
#else
static_assert(__builtin_offsetof(serverStatic_t, serverSnapshotTimes) == 0x664, "serverStatic_t.serverSnapshotTimes");
static_assert(__builtin_offsetof(serverStatic_t, time) == 0x6B0, "serverStatic_t.time");
static_assert(__builtin_offsetof(serverStatic_t, clients) == 0x6C0, "serverStatic_t.clients");
#endif

extern serverStatic_t svs;  // sv_main_mp.cpp

extern server_t sv;  // sv_main_mp.cpp

#ifdef T6_STORE
// 006EBCB0  server/sv_game.cpp:460 (inlined in the Store build)
inline void SV_LocateGameData(gentity_t *gEnts, int numGEntities, int sizeofGEntity_t, playerState_s *clients,
                              int sizeofGameClient, actor_t *gameActors, int sizeofGameActors)
{
	sv.gentities = gEnts;
	sv.gentitySize = sizeofGEntity_t;
	sv.num_entities = numGEntities;
	sv.gameClients = clients;
	sv.gameClientSize = sizeofGameClient;
	sv.gameActors = gameActors;
	sv.gameActorSize = sizeofGameActors;
}
#else
void SV_LocateGameData(gentity_t *gEnts, int numGEntities, int sizeofGEntity_t, playerState_s *clients,
                       int sizeofGameClient, actor_t *gameActors, int sizeofGameActors);
#endif
