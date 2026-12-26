// client/: the client's input, connection and per-client state.
#pragma once

#include "gfx_d3d/r_vidconfig.h"

struct Font_s;
struct Material;
struct ScreenPlacement;

#include "bgame/bg_public.h"
#include "game_mp/g_local_mp.h"  // entityState_s
#include "qcommon/qcommon.h"
#include "t6_assert.h"
#include "universal/q_shared.h"

struct dvar_t;

struct kbutton_t
{
	int down[2];          // the keys holding it down
	unsigned int downtime;
	unsigned int msec;    // time held since the last CL_KeyState
	bool active;          // down now
	bool wasPressed;      // went down since the last command
	float val;            // analog value of the key holding it
};

enum
{
	KB_LEFT, KB_RIGHT, KB_FORWARD, KB_BACK, KB_LOOKUP, KB_LOOKDOWN, KB_MOVELEFT, KB_MOVERIGHT, KB_STRAFE, KB_SPEED,
	KB_UP, KB_DOWN, KB_ANYUP, KB_MLOOK, KB_SPECTATE, KB_SPECNEXT, KB_SPECPREV, KB_ATTACK, KB_BREATH, KB_FRAG,
	KB_OFFHANDSECONDARY, KB_THROWBACK, KB_MELEE, KB_ACTIVATE, KB_RELOAD, KB_USE_RELOAD, KB_LEANLEFT, KB_LEANRIGHT,
	KB_PRONE, KB_CROUCH, KB_THROW, KB_STANCE, KB_SPRINT, KB_NIGHTVISION, KB_GAS, KB_REVERSE, KB_HANDBRAKE,
	KB_SWITCHSEAT, KB_VEHICLEATTACK, KB_VEHICLEATTACKSECOND, KB_VEHICLEMOVEUP, KB_VEHICLEMOVEDOWN, KB_VEHICLEBOOST,
	KB_JAM, KB_TALK, NUM_BUTTONS
};

enum StanceState
{
	CL_STANCE_STAND = 0,
	CL_STANCE_CROUCH = 1,
	CL_STANCE_PRONE = 2,
	CL_STANCE_DIVE_TO_PRONE = 3,
};

enum connstate_t
{
	CA_DISCONNECTED, CA_CINEMATIC, CA_UICINEMATIC, CA_LOGO, CA_CONNECTING, CA_CHALLENGING, CA_CONNECTED,
	CA_SENDINGSTATS, CA_LOADING, CA_PRIMED, CA_ACTIVE
};

enum clientMigState_t
{
	CMSTATE_INACTIVE = 0,
	CMSTATE_OLDHOSTLEAVING = 1,
	CMSTATE_LIMBO = 2,
	CMSTATE_NEWHOSTCONNECT = 3,
	CMSTATE_COUNT = 4,
};

// keyCatchers: who gets the keys (CL_CharEvent 00501520 tests them in this order).
enum
{
	KEYCATCH_CONSOLE = 0x1,
	KEYCATCH_UI = 0x8,
	KEYCATCH_LUI = 0x10,  // name made up
	KEYCATCH_MESSAGE = 0x20,  // the chat line
};

// client/cl_migration.cpp: the state a migrating client carries into the next host (0x43C bytes in both builds;
// no pointers). client/client.h's migrationPers in CL_LoadMigrationPers 00509740 and its inlined Store copy in
// CL_ParseGamestate 1401BA390.
struct MigrationPers
{
	int time;
	bool stanceHeld;
	unsigned char unknown5[3];
	StanceState stance;
	StanceState stancePosition;
	int stanceTime;
	Weapon cgameUserCmdWeapon;
	Weapon cgameUserCmdOffHandWeapon;
	Weapon weaponSelect;
	int weaponSelectTime;
	int weaponForcedSelectTime;
	Weapon weaponLatestPrimary;
	Weapon primaryWeaponForAlt[256];
	int holdBreathTime;
	int holdBreathInTime;
	int holdBreathDelay;
	float holdBreathFrac;
};
static_assert(sizeof(MigrationPers) == 0x43C, "MigrationPers");
static_assert(__builtin_offsetof(MigrationPers, stanceTime) == 0x10, "MigrationPers.stanceTime");
static_assert(__builtin_offsetof(MigrationPers, primaryWeaponForAlt) == 0x2C, "MigrationPers.primaryWeaponForAlt");
static_assert(__builtin_offsetof(MigrationPers, holdBreathTime) == 0x42C, "MigrationPers.holdBreathTime");
static_assert(__builtin_offsetof(MigrationPers, holdBreathFrac) == 0x438, "MigrationPers.holdBreathFrac");

struct clientUIActive_t
{
	int flags;
	int keyCatchers;
	connstate_t connectionState;
	int unknownC;
	clientMigState_t migrationState;
	MigrationPers migrationPers;
	int numVoicePacketsSent;
	int numVoicePacketsSentStart;
};
static_assert(__builtin_offsetof(clientUIActive_t, migrationPers) == 0x14, "clientUIActive_t.migrationPers");
static_assert(sizeof(clientUIActive_t) == 0x458, "clientUIActive_t");

extern clientUIActive_t clientUIActives[1];  // cl_main.cpp

// The connection to the server (0x358A8 bytes on the server); only what reconstructed code reads, at the server's
// offsets and the Store revision's (CG_DrawDisconnect 1400DA680's inlined CL_IsServerRestarting, CL_SendCmd
// 1401955B0's inlined CL_ReadyToSendPacket).
struct clientConnection_t
{
	int qport;
	ClientNum_t clientNum;  // CL_ParseGamestate 1401BA390 reads the gamestate's client number into it
	int lastPacketSentTime;
	int lastPacketTime;
	netadr_t serverAddress;
	int connectTime;
	int connectPacketCount;  // CL_ParseGamestate sets it to 0
	char serverMessage[256];
	int challenge;
	int checksumFeed;  // CL_ParseGamestate stores the gamestate's checksum feed
#ifdef T6_STORE
	unsigned char unknown134[0x4548 - 0x134];  // ReliableCommands (its pointer array widens)
	int serverMessageSequence;
	int serverCommandSequence;
	int lastExecutedServerCommand;
	char serverCommands[128][1024];
#else
	unsigned char unknown134[0x4340 - 0x134];  // ReliableCommands
	int serverMessageSequence;
	int serverCommandSequence;
	int lastExecutedServerCommand;
	char serverCommands[128][1024];
#endif
	bool isServerRestarting;
	bool areTexturesLoaded;
	bool hostCompromised;
	bool serverIdSet;  // unnamed byte at +0x2434f / +0x24557: 0 until CG_Init finishes; gates the serverId update
	netchan_t netchan;
	// netchanOutgoingBuffer .. : not read yet
};
#ifdef T6_STORE
static_assert(__builtin_offsetof(clientConnection_t, serverAddress) == 0x10, "clientConnection_t.serverAddress");
static_assert(__builtin_offsetof(clientConnection_t, connectPacketCount) == 0x28, "clientConnection_t.serverAddress");
static_assert(__builtin_offsetof(clientConnection_t, checksumFeed) == 0x130, "clientConnection_t.checksumFeed");
static_assert(__builtin_offsetof(clientConnection_t, serverMessageSequence) == 0x4548, "clientConnection_t");
static_assert(__builtin_offsetof(clientConnection_t, serverCommandSequence) == 0x454C, "clientConnection_t");
static_assert(__builtin_offsetof(clientConnection_t, isServerRestarting) == 0x24554, "clientConnection_t");
static_assert(__builtin_offsetof(clientConnection_t, serverIdSet) == 0x24557, "clientConnection_t.serverIdSet");
static_assert(__builtin_offsetof(clientConnection_t, netchan) == 0x24558, "clientConnection_t.netchan");
#else
static_assert(__builtin_offsetof(clientConnection_t, serverMessageSequence) == 0x4340, "clientConnection_t");
static_assert(__builtin_offsetof(clientConnection_t, serverCommandSequence) == 0x4344, "clientConnection_t");
static_assert(__builtin_offsetof(clientConnection_t, isServerRestarting) == 0x2434C, "clientConnection_t");
static_assert(__builtin_offsetof(clientConnection_t, serverIdSet) == 0x2434F, "clientConnection_t.serverIdSet");
static_assert(__builtin_offsetof(clientConnection_t, netchan) == 0x24350, "clientConnection_t.netchan");
#endif
static_assert(__builtin_offsetof(clientConnection_t, lastPacketSentTime) == 0x8, "clientConnection_t");

extern clientConnection_t *clientConnections;  // cl_main.cpp: allocated for cl_maxLocalClients

// client/client.h's per-local-client accessors (the asserts name the header as client_mp's sources include it). One
// local client: the index is always 0.

// 00464890  client/client.h:639
inline clientUIActive_t *CL_GetLocalClientUIGlobals(LocalClientNum_t localClientNum)
{
	assertf_in("c:\\t6\\code\\src\\client_mp\\../client/client.h", 644, (localClientNum == 0),
	           "(localClientNum) = %i", localClientNum);
	return &clientUIActives[0];
}

// 004648D0  client/client.h:683 (inlined in the Store build)
inline clientConnection_t *CL_GetLocalClientConnection(LocalClientNum_t localClientNum)
{
	assert_in("c:\\t6\\code\\src\\client_mp\\../client/client.h", 684, clientConnections);
	assertf_in("c:\\t6\\code\\src\\client_mp\\../client/client.h", 689, (localClientNum == 0),
	           "(localClientNum) = %i", localClientNum);
	return clientConnections;
}

// 0041D9A0  client/client.h:696
inline connstate_t CL_GetLocalClientConnectionState(LocalClientNum_t localClientNum)
{
	assertf_in("c:\\t6\\code\\src\\client_mp\\../client/client.h", 701, (localClientNum == 0),
	           "(localClientNum) = %i", localClientNum);
	return clientUIActives[0].connectionState;
}

// 00426AD0  client/client.h:753
inline clientMigState_t CL_GetLocalClientMigrationState(LocalClientNum_t localClientNum)
{
	assertf_in("c:\\t6\\code\\src\\client_mp\\../client/client.h", 758, (localClientNum == 0),
	           "(localClientNum) = %i", localClientNum);
	return clientUIActives[0].migrationState;
}

struct alignas(8) clSnapshot_t  // playerState_s holds 8-byte members
{
	int valid;
	int snapFlags;
	int serverTime;
	int physicsTime;
	int messageNum;
	int deltaNum;
	int ping;
	int cmdNum;
	playerState_s ps;
	int numEntities;
	int numClients;
	int numActors;
	int parseMatchStateIndex;
	int parseEntitiesIndex;
	int parseClientsIndex;
	int parseActorsIndex;
	int serverCommandNum;
};
static_assert(sizeof(clSnapshot_t) == 0x2A48, "clSnapshot_t");
static_assert(__builtin_offsetof(clSnapshot_t, numEntities) == 0x2A28, "clSnapshot_t.numEntities");
static_assert(__builtin_offsetof(clSnapshot_t, parseEntitiesIndex) == 0x2A38, "clSnapshot_t.parseEntitiesIndex");

struct MatchState;
// clientState_s, actorState_s: qcommon/qcommon.h
// cl_input.cpp: what each sent packet recorded (0xC bytes)
struct outPacket_t
{
	int p_cmdNumber;
	int p_serverTime;
	int p_realtime;
};

// cl_parse.cpp: what the client predicted at a server time (0x78 bytes), for the fields a snapshot leaves out.
struct ClientArchiveData
{
	int serverTime;
	vec3_t origin;
	vec3_t velocity;
	int bobCycle;
	int movementDir;
	PlayerVehicleState playerVehStateClientArchive;
};
static_assert(sizeof(ClientArchiveData) == 0x78, "ClientArchiveData");

// The server PDB's declaration. Pointer fields keep their types, so the Store build's x64 layout follows (they
// widen to 8 bytes: everything from usingAds moves 0x18 further in), and its smaller usercmd_s shrinks the ring.
struct clientActive_t
{
	MatchState *parseMatchStatesBuf;
	int numParseMatchStates;
	int maxParseMatchStates;
	entityState_s *parseEntitiesBuf;
	int numParseEntities;
	int maxParseEntities;
	clientState_s *parseClientsBuf;
	int numParseClients;
	int maxParseClients;
	actorState_s *parseActorsBuf;
	int numParseActors;
	int maxParseActors;
	outPacket_t *outPackets;
	clSnapshot_t *snapshots;
	int packetBackupCount;
	int packetBackupMask;
	int gameStateMarker;
	bool usingAds;
	int timeoutcount;
	clSnapshot_t snap;
	int snapServerTime;
	int oldSnapServerTime;
	bool alwaysFalse;
	int serverTime;
	int oldServerTime;
	int oldFrameServerTime;
#ifdef T6_STORE
	int serverTimeDelta;
	int extrapolatedSnapshot;
	int newSnapshots;  // Demo_ParseSnapshot 1405EDEC8 sets it
	int serverId;  // CL_ParseGamestate 1401BA390's inlined CL_ServerIdChanged
	unsigned char unknown2AD8[0x2BD4 - 0x2AD8];  // forceNewSnapshots .. mapname
	int parseMatchStateIndex;
	int parseEntitiesIndex;  // CL_ParsePacketEntities 1401BB1EC
	int parseClientsIndex;
	int parseActorsIndex;    // Demo_ParseSnapshot 1405ED7C8
#else
	unsigned char unknown2AB0[0x2BC0 - 0x2AB0];  // serverTimeDelta .. parseMatchStatesIndex
	int parseEntitiesIndex;
	unsigned char unknown2BC4[0x2BCC - 0x2BC4];  // parseClientsIndex, parseActorsIndex
#endif
	bool stanceHeld;
	StanceState stance;
	StanceState stancePosition;
	int stanceTime;
	bool weapNextHeld;
	int weapNextTime;
	bool switchingToInventory;
	Weapon cgameUserCmdWeapon;
	Weapon cgameUserCmdOffHandWeapon;
	Weapon cgameUserCmdLastWeaponForAlt;
	float cgameFOVSensitivityScale;
	float cgameMaxPitchSpeed;
	float cgameMaxYawSpeed;
	vec3_t cgameKickAngles;
	vec3_t cgameOrigin;  // the predicted state a packet reports (CL_SetUserCmdOrigin)
	vec3_t cgameVelocity;
	PlayerVehicleState cgamePlayerVehState;
	int cgameBobCycle;
	int cgameMovementDir;
	bitarray<64> cgameExtraButton_bits;
	int cgamePredictedDataServerTime;
	vec3_t viewangles;
	int skelTimeStamp;
	volatile int skelMemPos;
	char skelMemory[262144];
	char *skelMemoryStart;
	bool allowedAllocSkel;
	usercmd_s cmds[128];  // a ring: cmdNumber & 0x7F
	int cmdNumber;
#ifdef T6_STORE
	ClientArchiveData clientArchive[256];  // a ring: the predicted origin and vehicle at each sent command's time
	int clientArchiveIndex;
	entityState_s entityBaselines[1024];  // MSG_ReadDeltaEntity's destination in CL_ParseGamestate
	unsigned char unknown8A2CC[0x8A3D0 - 0x8A2CC];  // corruptedTranslationFile .. translationVersion
#else
	unsigned char unknown44EAC[0x8A7B4 - 0x44EAC];  // clientArchive .. translationVersion
#endif
	int lastFireTime;
	bool useHeld;
	int useTime;
	int useCount;
	int wasInVehicle;
	int serverFrameMS;
	int serverKbps;
	int serverKbpsAvg[2];
	int serverKbpsCount[2];
};
#ifdef T6_STORE
// t6mp_msstore, from its code: CL_KeyMove 140192D50, CL_MouseMove 1401930F0, CL_CreateNewCommands 1401954D0
static_assert(__builtin_offsetof(clientActive_t, outPackets) == 0x40, "clientActive_t.outPackets");
static_assert(__builtin_offsetof(clientActive_t, packetBackupMask) == 0x54, "clientActive_t.packetBackupMask");
static_assert(__builtin_offsetof(clientActive_t, usingAds) == 0x5C, "clientActive_t.usingAds");
static_assert(__builtin_offsetof(clientActive_t, serverTime) == 0x2ABC, "clientActive_t.serverTime");
static_assert(__builtin_offsetof(clientActive_t, snap) == 0x68, "clientActive_t.snap");
static_assert(__builtin_offsetof(clientActive_t, stanceHeld) == 0x2BE4, "clientActive_t.stanceHeld");
static_assert(__builtin_offsetof(clientActive_t, switchingToInventory) == 0x2BFC, "clientActive_t.switchingToInventory");
static_assert(__builtin_offsetof(clientActive_t, cgameFOVSensitivityScale) == 0x2C0C, "clientActive_t.cgameFOVSensitivityScale");
static_assert(__builtin_offsetof(clientActive_t, cgameMaxYawSpeed) == 0x2C14, "clientActive_t.cgameMaxYawSpeed");
static_assert(__builtin_offsetof(clientActive_t, viewangles) == 0x2CA4, "clientActive_t.viewangles");
static_assert(__builtin_offsetof(clientActive_t, cmds) == 0x42CC4, "clientActive_t.cmds");
static_assert(__builtin_offsetof(clientActive_t, cmdNumber) == 0x44AC4, "clientActive_t.cmdNumber");
static_assert(__builtin_offsetof(clientActive_t, serverId) == 0x2AD4, "clientActive_t.serverId");
static_assert(__builtin_offsetof(clientActive_t, entityBaselines) == 0x4C2CC, "clientActive_t.entityBaselines");
static_assert(__builtin_offsetof(clientActive_t, lastFireTime) == 0x8A3D0, "clientActive_t.lastFireTime");
static_assert(__builtin_offsetof(clientActive_t, useTime) == 0x8A3D8, "clientActive_t.useTime");
static_assert(__builtin_offsetof(clientActive_t, wasInVehicle) == 0x8A3E0, "clientActive_t.wasInVehicle");
static_assert(__builtin_offsetof(clientActive_t, parseEntitiesIndex) == 0x2BD8, "clientActive_t.parseEntitiesIndex (Store)");
static_assert(__builtin_offsetof(clientActive_t, newSnapshots) == 0x2AD0, "clientActive_t.newSnapshots (Store)");
static_assert(__builtin_offsetof(clientActive_t, parseActorsIndex) == 0x2BE0, "clientActive_t.parseActorsIndex (Store)");
static_assert(__builtin_offsetof(clientActive_t, snapshots) == 0x48, "clientActive_t.snapshots (Store)");
static_assert(__builtin_offsetof(clientActive_t, snap) == 0x68, "clientActive_t.snap (Store)");
static_assert(__builtin_offsetof(clientActive_t, clientArchive) == 0x44AC8, "clientActive_t.clientArchive (Store)");
static_assert(__builtin_offsetof(clientActive_t, clientArchiveIndex) == 0x4C2C8, "clientActive_t.clientArchiveIndex (Store)");
static_assert(sizeof(clientActive_t) == 0x8A400, "clientActive_t (Store)");
#else
static_assert(sizeof(clientActive_t) == 0x8A7E0, "clientActive_t");
static_assert(__builtin_offsetof(clientActive_t, serverTime) == 0x2AA4, "clientActive_t.serverTime");
static_assert(__builtin_offsetof(clientActive_t, cgameMaxYawSpeed) == 0x2BFC, "clientActive_t.cgameMaxYawSpeed");
static_assert(__builtin_offsetof(clientActive_t, wasInVehicle) == 0x8A7C4, "clientActive_t.wasInVehicle");
static_assert(__builtin_offsetof(clientActive_t, cmdNumber) == 0x44EA8, "clientActive_t.cmdNumber");
static_assert(__builtin_offsetof(clientActive_t, snap) == 0x50, "clientActive_t.snap");
static_assert(__builtin_offsetof(clientActive_t, stance) == 0x2BD0, "clientActive_t.stance");
static_assert(__builtin_offsetof(clientActive_t, viewangles) == 0x2C8C, "clientActive_t.viewangles");
static_assert(__builtin_offsetof(clientActive_t, lastFireTime) == 0x8A7B4, "clientActive_t.lastFireTime");
#endif

struct clientMouse_t
{
	int mouseDx[2];
	int mouseDy[2];
	int mouseIndex;
};

// usercmd_s.button_bits (bitarray<64>, bit 0 the first word's top bit). Names are descriptive, from what cl_input.cpp
// does with them.
enum
{
	BUTTON_ATTACK = 0,                  // PM_Weapon tests the first word's sign
	BUTTON_SPRINT = 1,
	BUTTON_PRONE = 8,
	BUTTON_CROUCH = 9,
	BUTTON_ADS = 11,
	BUTTON_STANCE_KEY = 12,             // a hold-to-crouch or hold-to-prone key is down
	BUTTON_DIVE_TO_PRONE = 44,
	BUTTON_USE_DOUBLE_TAP = 50,
	BUTTON_AIRBURST_MARK = 51,          // usercmd_s.airburstMarkDistance holds a distance
	BUTTON_SWITCH_TO_INVENTORY = 53,
};

#ifdef T6_STORE
// The Store's game state (the server's gameState_t 2806 strings wide; here 2805): the offsets, checksums and
// string pool CL_ParseGamestate and StoreConfigString fill, then the counts and the fields read at game state end
// (dataCount +0x157A8, matchUIVisibilityFlags +0x157B0, scr_checksum +0x157B4, clientfield_hash +0x157C0,
// server_highest_clientfield_version +0x157C4).
struct gameState_t
{
	int stringOffsets[2805];
	unsigned int stringChecksums[2805];
	char stringData[0x10000];
	int dataCount;
	int stringUpdateFrameNumber;
	int matchUIVisibilityFlags;
	int scr_checksum[3];
	unsigned int clientfield_hash;
	unsigned int server_highest_clientfield_version;
};
static_assert(sizeof(gameState_t) == 0x157C8, "gameState_t (Store)");
static_assert(__builtin_offsetof(gameState_t, stringChecksums) == 0x2BD4, "gameState_t.stringChecksums");
static_assert(__builtin_offsetof(gameState_t, stringData) == 0x57A8, "gameState_t.stringData");
static_assert(__builtin_offsetof(gameState_t, dataCount) == 0x157A8, "gameState_t.dataCount");
static_assert(__builtin_offsetof(gameState_t, matchUIVisibilityFlags) == 0x157B0, "gameState_t.matchUIVisibilityFlags");
static_assert(__builtin_offsetof(gameState_t, scr_checksum) == 0x157B4, "gameState_t.scr_checksum");
static_assert(__builtin_offsetof(gameState_t, clientfield_hash) == 0x157C0, "gameState_t.clientfield_hash");
static_assert(__builtin_offsetof(gameState_t, server_highest_clientfield_version) == 0x157C4,
              "gameState_t.server_highest_clientfield_version");
#endif

#ifdef T6_STORE
// Server PDB serverInfo_t. Campaign UI_BuildServerDisplayList (1403A737B)
// uses a shorter record with the dirty flag four bytes earlier.
struct StoreServerInfo
{
	unsigned char unknown0[0x73];
	bool dirty;
	unsigned char unknown74[0x80 - 0x74];
	short ping;
	int pingedTime;
	unsigned char unknown88[0x110 - 0x88];
};

struct CampaignServerInfo
{
	unsigned char unknown0[0x6f];
	bool dirty;
	unsigned char unknown70[0x7c - 0x70];
	short ping;
	unsigned char unknown7e[0x108 - 0x7e];
};
static_assert(sizeof(StoreServerInfo) == 0x110 && __builtin_offsetof(StoreServerInfo, pingedTime) == 0x84,
              "Store server browser");
static_assert(sizeof(CampaignServerInfo) == 0x108 && __builtin_offsetof(CampaignServerInfo, ping) == 0x7c,
              "Campaign server browser");
#endif

// The Store revision has one int fewer before frametime, devGuiStarted: the Store has no developer GUI (its cls is at
// 142CB7C80: hunkUsersStarted set to 1 at 1401A9E49, servername at +4; the field's key handler tests uiStarted at
// +0x14C before adjusting the scroll, 1401A4BDE, as the server's does at 004FF1E6; CL_CreateCmd 140194E20 reads
// frametime at +0x150, CL_Input 1401974A0 writes inputUpdatedPrevFrame at +0x160). Its size isn't known.
struct clientStatic_t
{
	unsigned char unknown0[0x14C];
	int uiStarted;
#ifndef T6_STORE
	int devGuiStarted;
#endif
	int frametime;  // milliseconds this frame
	float frametime_base;
	int realtime;
	int realFrametime;
	bool inputUpdatedPrevFrame;
#ifdef T6_STORE
	unsigned char unknown161[0x188 - 0x161];  // logo, widened pointers
	vec3_t mapCenter;  // CL_ParseGamestate 1401BA390's mapcenter config string target (142CB7E08)
	int numlocalservers;
	union
	{
		StoreServerInfo localServers[128];
		CampaignServerInfo campaignLocalServers[128];
	};
	unsigned char unknown8998[0x89A8 - 0x8998];
#else
	unsigned char unknown165[0x89A0 - 0x165];
#endif
	// CL_InitRenderer registers these in order (the Store's 1401AEB00 stores the first at 1401AEC3C)
	Material *whiteMaterial;
	Material *consoleMaterial;
	Material *spinnerMaterial;
	Material *loaderMaterial;
	Font_s *consoleFont;  // the Store's CL_InitRenderer (1401AEB00) registers it at 1401AED26
	vidConfig_t vidConfig;  // the Store's ScrPlace_HiResApplyRect (in ScrPlace_ApplyRect 1401F65E0) reads +8 and +0xC
#ifdef T6_STORE
	unsigned char unknown8A10[0x8DA8 - 0x8A10];  // clientDebug .. xnaddrs
	int serverId;  // CL_ParseGamestate's inlined CL_ServerIdChanged (142CC0A28)
	unsigned char unknown8DAC[0xB810 - 0x8DAC];
	int nextNoDeltaEntity;                   // CL_ParsePacketEntities 1401BB1D0 (142CC3490)
	entityState_s noDeltaEntities[1024];     // a snapshot's entities when it has no delta frame (snapFlags 0x10)
	gameState_t gameState;  // 142D01494: CL_ParseGamestate's gamestate parsing state
#else
	unsigned char unknown89F4[0x5EF88 - 0x89F4];
#endif
};
#ifdef T6_STORE
static_assert(__builtin_offsetof(clientStatic_t, uiStarted) == 0x14C, "clientStatic_t (Store)");
static_assert(__builtin_offsetof(clientStatic_t, inputUpdatedPrevFrame) == 0x160, "clientStatic_t (Store)");
static_assert(__builtin_offsetof(clientStatic_t, mapCenter) == 0x188, "clientStatic_t.mapCenter (Store)");
static_assert(__builtin_offsetof(clientStatic_t, localServers) == 0x198, "clientStatic_t.localServers (Store)");
static_assert(__builtin_offsetof(clientStatic_t, numlocalservers) == 0x194, "clientStatic_t.numlocalservers (Store)");
static_assert(__builtin_offsetof(clientStatic_t, whiteMaterial) == 0x89A8, "clientStatic_t (Store)");
static_assert(__builtin_offsetof(clientStatic_t, consoleFont) == 0x89C8, "clientStatic_t (Store)");
static_assert(__builtin_offsetof(clientStatic_t, vidConfig) == 0x89D0, "clientStatic_t (Store)");
static_assert(__builtin_offsetof(clientStatic_t, serverId) == 0x8DA8, "clientStatic_t.serverId (Store)");
static_assert(__builtin_offsetof(clientStatic_t, gameState) == 0x49814, "clientStatic_t.gameState (Store)");
static_assert(__builtin_offsetof(clientStatic_t, nextNoDeltaEntity) == 0xB810, "clientStatic_t.nextNoDeltaEntity (Store)");
#else
static_assert(sizeof(clientStatic_t) == 0x5EF88, "clientStatic_t");
static_assert(__builtin_offsetof(clientStatic_t, uiStarted) == 0x14C, "clientStatic_t");
static_assert(__builtin_offsetof(clientStatic_t, inputUpdatedPrevFrame) == 0x164, "clientStatic_t");
static_assert(__builtin_offsetof(clientStatic_t, whiteMaterial) == 0x89A0, "clientStatic_t");
static_assert(__builtin_offsetof(clientStatic_t, consoleFont) == 0x89B0, "clientStatic_t");
static_assert(__builtin_offsetof(clientStatic_t, vidConfig) == 0x89B4, "clientStatic_t");
#endif

extern clientStatic_t cls;  // cl_main.cpp
#ifdef T6_STORE
// 004F0860  client_mp/cl_cgame_mp.cpp:998 (inlined, without its bound assert: B0187)
inline const char *CL_GetConfigString(int configStringIndex)
{
	return cls.gameState.stringData + cls.gameState.stringOffsets[configStringIndex];
}
#endif

// cl_parse.cpp, cl_parse_mp.cpp: a snapshot's entities
void CL_CopyOldEntity(clientActive_t *cl, clSnapshot_t *frame, entityState_s *old);
int CL_DeltaEntity(clientActive_t *cl, msg_t *msg, int time, clSnapshot_t *frame, int newnum, entityState_s *old);
int CL_ParsePacketEntities(clientActive_t *cl, msg_t *msg, int time, clSnapshot_t *oldframe, clSnapshot_t *newframe);

// cl_main.cpp
extern unsigned int frame_msec;
extern int cl_maxLocalClients;
extern clientActive_t *clients;  // allocated for cl_maxLocalClients

// 0042E740  client/client.h:665 (the Store build inlines it everywhere). Returns the one clientActive_t, or null for
// an index past cl_maxLocalClients.
inline clientActive_t *CL_GetLocalClientGlobals(LocalClientNum_t localClientNum)
{
	if (localClientNum >= cl_maxLocalClients)
		return 0;
	assert_in("c:\\t6\\code\\src\\client_mp\\../client/client.h", 669, clients);
	assertf_in("c:\\t6\\code\\src\\client_mp\\../client/client.h", 676, (localClientNum == 0),
	           "(localClientNum) = %i", localClientNum);
	return clients;
}

// cl_cgame_mp.cpp: the cgame's view of the command ring and the connection
int CL_GetUserCmd(LocalClientNum_t localClientNum, int cmdNumber, usercmd_s *ucmd);
int CL_GetCurrentCmdNumber(LocalClientNum_t localClientNum);
bool CL_IsServerRestarting(LocalClientNum_t localClientNum);

// cl_input.cpp
bool IN_IsTalkKeyHeld();

// ---- cl_keys.cpp: the input field and the key states -------------------------------------------------------------
#define MAX_EDIT_LINE 256

// An edit line (the console's input, chat)
struct field_t
{
	int cursor;
	int scroll;
	int drawWidth;
	int widthInPixels;
	float charHeight;
	int fixedSize;  // the console's font at a fixed size, not the UI's scaled one
	char buffer[MAX_EDIT_LINE];
};
static_assert(sizeof(field_t) == 0x118, "field_t");

enum Bind_t : int
{
	KEY_BIND_NONE = 0,
};

struct KeyState
{
	int down;
	int repeats;
	Bind_t binding[2];
#ifndef T6_STORE  // the Store keys are 0x10 bytes apart (its CL_KeyEvent writes binding at [0x140E5D36C + 0x10 * key])
	const char *bindingCheat;
#endif
};

enum LocSelInputState : int
{
	LOC_SEL_INPUT_NONE = 0,
	LOC_SEL_INPUT_CONFIRM = 1,
	LOC_SEL_INPUT_YAW = 2,
	LOC_SEL_INPUT_CANCEL = 3,
};

struct PlayerKeyState
{
	field_t chatField;
	int chat_team;
	int overstrikeMode;
	int anyKeyDown;
	KeyState keys[256];
	LocSelInputState locSelInputState;
};
#ifdef T6_STORE
// t6mp_msstore: playerKeys at 140E5D240, 0x1128 bytes per local client; chat_team at +0x118, the keys at +0x124
static_assert(sizeof(KeyState) == 0x10 && sizeof(PlayerKeyState) == 0x1128, "PlayerKeyState (Store)");
static_assert(__builtin_offsetof(PlayerKeyState, keys) == 0x124, "PlayerKeyState.keys (Store)");
#else
static_assert(sizeof(KeyState) == 0x14 && sizeof(PlayerKeyState) == 0x1528, "PlayerKeyState");
#endif

extern PlayerKeyState playerKeys[MAX_LOCAL_CLIENTS];

void Field_Clear(field_t *edit);
void Field_AdjustScroll(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, field_t *edit);
bool Field_Paste(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, field_t *edit);
bool Field_CharEvent(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, field_t *edit, int ch);

// The console's input line and its history (cl_console.cpp; the Store build has none of these).
#define COMMAND_HISTORY 32
extern field_t g_consoleField;
extern field_t historyEditLines[COMMAND_HISTORY];
extern int historyLine;      // the history line being shown
extern int nextHistoryLine;  // the line the next command goes into (lines count up; their slot is this % 32)
extern int g_console_field_width;
extern float g_console_char_height;

// cl_console.cpp
bool Con_CycleAutoComplete(int step);
bool Con_CancelAutoComplete();
void Con_AllowAutoCompleteCycling(bool isAllowed);
bool Con_CommitToAutoComplete();
void Con_PageUp();
void Con_PageDown();
void Con_Top();
void Con_Bottom();

// cl_keys.cpp
void CompleteCommand(LocalClientNum_t localClientNum);
void Console_Key(LocalClientNum_t localClientNum, int key);
bool Key_IsCatcherActive(LocalClientNum_t localClientNum, int mask);
void CL_ConsoleCharEvent(LocalClientNum_t localClientNum, int key);
void CL_CharEvent(LocalClientNum_t localClientNum, int key);

bool CL_AllLocalClientsDisconnected();  // cl_main.cpp
