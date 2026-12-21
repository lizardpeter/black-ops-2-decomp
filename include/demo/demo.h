// demo: demo recording and playback (demo_common.cpp and the files around it).
#pragma once

#include "qcommon/qcommon.h"
#include "game_mp/g_local_mp.h"  // entityState_s

enum demoState
{
	DEMO_STATE_IDLE = 0,
	DEMO_STATE_RECORDING = 1,
	DEMO_STATE_PLAYING = 2,
	DEMO_STATE_COUNT = 3,
};

enum demoCameraMode
{
	DEMO_CAMERA_MODE_NONE = 0,
	DEMO_CAMERA_MODE_THIRDPERSON = 1,
	DEMO_CAMERA_MODE_FREECAM = 2,
	DEMO_CAMERA_MODE_COUNT = 3,
};

enum demoClipState
{
	DEMO_CLIP_IDLE = 0,
	DEMO_CLIP_RECORD_UNCOMPRESSED_SNAPHOT = 1,
	DEMO_CLIP_RECORD_CONTINUOUS = 2,
	DEMO_CLIP_PAUSED = 3,
	DEMO_CLIP_PREVIEW = 4,
	DEMO_CLIP_STREAMING = 5,
};

// The part of demoMain the snapshot readers keep (0x71680 bytes, no pointers: the same in every build).
struct demoSnapshotData
{
	int messageNum;
	int serverCommandNum;
	int deltaNum;
	int serverTime;
	int physicsTime;
	int snapFlags;
	unsigned char unknown18[0x2F590 - 0x18];  // matchState, ps[18]
	entityState_s ent[1024];
	int entClientMask[1024][2];
	int prevNumEntities;
	unsigned char unknown6F594[0x71680 - 0x6F594];  // client[18], prevNumClients, actor[32], prevNumActors
};
static_assert(sizeof(demoSnapshotData) == 0x71680, "demoSnapshotData");
static_assert(__builtin_offsetof(demoSnapshotData, entClientMask) == 0x6D590, "demoSnapshotData.entClientMask");

// Demo playback's state (0x26A980 bytes on the server); only the fields reconstructed code reads. The Store's
// revision has the free camera's lock 0x80 bytes further on (its CL_CreateCmd 140194E20).
struct demoPlayback
{
	unsigned char unknown0[0x14];
	bool requestedForScreenshotCapture;
#if defined(_WIN64)
	unsigned char unknown15[0x63579 - 0x15];  // the Store's hide flags are 0x10 further on (Demo_HiResScreenshotInternal)
#else
	unsigned char unknown15[0x63569 - 0x15];
#endif
	bool hideGameHud;
	bool hideDemoHud;
#if defined(_WIN64)
	unsigned char unknown6357B[0x63580 - 0x6357B];
	demoSnapshotData prevSnapshot;  // Demo_ParseSnapshot 1405ED3D0 saves demo.snapshot here before each snapshot
#else
	unsigned char unknown6356B[0xD4C00 - 0x6356B];
#endif
	demoCameraMode cameraMode;
#if defined(_WIN64)
	unsigned char unknownD4C04[0xEBD34 - 0xD4C04];
#else
	unsigned char unknownD4C04[0xEBCB4 - 0xD4C04];
#endif
	int freeCameraLockedEntity;
	bool freeCameraLockedOnEntityActive;
#if defined(_WIN64)
	unsigned char unknownEBD39[0xEE828 - 0xEBD39];
	msg_t clipRecordingMsg;  // Demo_ReadPacketEntities 1405EB2A0 writes the clip being recorded here
	unsigned char unknownEE860[0x1017A4 - 0xEE860];
	int clipState;           // demoClipState: 2 is DEMO_CLIP_RECORD_CONTINUOUS
	int clipTime;
	int clipServerTime;
	int prevClipTime;
	int originalFilmTime;    // Demo_ParseSnapshot 1405ED55A
#endif
};

// The demo system's state (0xB0700 bytes in the server's PDB); only the fields reconstructed code reads. The Store's
// revision has four more bytes before state (its demo is at 1425A3280: state at +0x88, playback at +0xB0680).
struct demoGameSettings
{
	bool onlinegame;
	bool xblive_privatematch;
	bool xblive_wagermatch;
	bool systemlink;
	bool isClientConsole;
	bool isDedicatedServer;
};

// The demo file header (0x18 bytes, no pointers). Its version is what CL_ParseGamestate 1401BA390 tests through
// Demo_IsVersionAtLeast(8) before reading the BSP checksum.
struct demoHeader
{
	int version;
	int maxClients;
	ClientNum_t defaultClient;
	bool isDemoClip;
	bool hasExtraNetworkProfileData;
	bool isZombie;
	demoGameSettings settings;
	unsigned char unknown15[3];
};
static_assert(sizeof(demoHeader) == 0x18, "demoHeader");

struct demoMain
{
	char demoName[128];
	int demoFileHandle;
#if defined(_WIN64)
	int unknown84;
#endif
	demoState state;
#if defined(_WIN64)
	unsigned char unknown8C[0x200DC - 0x8C];
	demoHeader header;  // Store: 1425A3280 + 0x200DC (version at 1425C335C)
	unsigned char unknown200F4[0x2AF80 - 0x200F4];
#else
	unsigned char unknown88[0x200C8 - 0x88];
	demoHeader header;
	unsigned char unknown200E0[0x2AF80 - 0x200E0];
#endif
	demoSnapshotData snapshot;
	int prevNumParsedEntities;
	int prevNumParsedClients;
	int prevNumParsedActors;
	unsigned char unknown9C60C[0x9C674 - 0x9C60C];  // playerSessionState .. svMaxBytesPerFrame
	unsigned char spawnDebugBuffer[16384];
	int spawnDebugBufferPos;
	unsigned char unknownA0678[0xB0680 - 0xA0678];  // memBlock
	demoPlayback *playback;
	bool playbackInited;
};
#if defined(_WIN64)
static_assert(__builtin_offsetof(demoMain, state) == 0x88, "demoMain.state (Store)");
static_assert(__builtin_offsetof(demoMain, header) == 0x200DC, "demoMain.header (Store)");
static_assert(__builtin_offsetof(demoHeader, version) == 0, "demoHeader.version");
static_assert(__builtin_offsetof(demoMain, playbackInited) == 0xB0688, "demoMain.playbackInited (Store)");
static_assert(__builtin_offsetof(demoMain, snapshot) == 0x2AF80, "demoMain.snapshot (Store)");  // ent at 1425FD790
static_assert(__builtin_offsetof(demoMain, prevNumParsedEntities) == 0x9C600, "demoMain.prevNumParsedEntities (Store)");
static_assert(__builtin_offsetof(demoMain, spawnDebugBufferPos) == 0xA0674, "demoMain.spawnDebugBufferPos (Store)");
static_assert(__builtin_offsetof(demoPlayback, clipRecordingMsg) == 0xEE828, "demoPlayback.clipRecordingMsg (Store)");
static_assert(__builtin_offsetof(demoPlayback, clipState) == 0x1017A4, "demoPlayback.clipState (Store)");
static_assert(__builtin_offsetof(demoPlayback, prevSnapshot) == 0x63580, "demoPlayback.prevSnapshot (Store)");
static_assert(__builtin_offsetof(demoPlayback, cameraMode) == 0xD4C00, "demoPlayback.cameraMode (Store)");
static_assert(__builtin_offsetof(demoPlayback, originalFilmTime) == 0x1017B4, "demoPlayback.originalFilmTime (Store)");
static_assert(__builtin_offsetof(demoPlayback, freeCameraLockedOnEntityActive) == 0xEBD38, "demoPlayback (Store)");
// Demo_HiResScreenshotInternal 1405DF940: +0x14 cleared after the capture, +0x6357A and +0x63579 saved, set, restored
static_assert(__builtin_offsetof(demoPlayback, hideGameHud) == 0x63579, "demoPlayback.hideGameHud (Store)");
#else
static_assert(__builtin_offsetof(demoMain, playbackInited) == 0xB0684, "demoMain.playbackInited");
static_assert(__builtin_offsetof(demoMain, header) == 0x200C8, "demoMain.header");
static_assert(__builtin_offsetof(demoMain, spawnDebugBuffer) == 0x9C674, "demoMain.spawnDebugBuffer");
static_assert(__builtin_offsetof(demoPlayback, freeCameraLockedOnEntityActive) == 0xEBCB8, "demoPlayback");
static_assert(__builtin_offsetof(demoPlayback, hideDemoHud) == 0x6356A, "demoPlayback.hideDemoHud");
#endif

extern demoMain demo;  // demo_common.cpp

bool Demo_IsPlaying();
void Demo_AdjustTimeForEntityState(int time, int clipServerTime, entityState_s *es);
int Demo_ReadPacketEntities(LocalClientNum_t localClientNum, msg_t *msg, int time, int deltaNum);
void Demo_ReadMatchState(LocalClientNum_t localClientNum, msg_t *msg, int time);
playerState_s Demo_ReadPlayerStates(LocalClientNum_t localClientNum, msg_t *msg, int time);
int Demo_ReadPacketClients(LocalClientNum_t localClientNum, msg_t *msg, int time, int deltaNum);
int Demo_ReadPacketActors(LocalClientNum_t localClientNum, msg_t *msg, int time, int deltaNum);
void Demo_ReadCustomSnapshotInformation(LocalClientNum_t localClientNum, msg_t *msg);
void Demo_WriteCustomSnapshotInformation(LocalClientNum_t localClientNum, msg_t *msg);
bool Demo_ShouldGenerateKeyFrameSnapshot(LocalClientNum_t localClientNum, int time);
void Demo_GenerateKeyFrameSnapshot(LocalClientNum_t localClientNum, demoSnapshotData *snapshot);
void Demo_SetupPlaybackForClient(LocalClientNum_t localClientNum, playerState_s *ps);
void Demo_ParseSnapshot(LocalClientNum_t localClientNum, msg_t *msg);
// glass/glass_client.cpp: the Store's copy takes an unused first argument, as GlassesClient_ParseSnapshot does
void GlassCl_WriteDemoSnapshot(int unused, msg_t *msg);
bool Demo_IsPlaybackInited();
bool Demo_IsThirdPersonCamera();
bool Demo_IsAnyFreeMoveCamera();
bool Demo_IsFreeCameraLockedOnEntity();
void Demo_ClampViewAngleForLockedOnEntity(LocalClientNum_t localClientNum);
