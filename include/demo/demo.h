// demo: demo recording and playback (demo_common.cpp and the files around it).
#pragma once

#include "qcommon/qcommon.h"
#include "game_mp/g_local_mp.h"  // entityState_s
#if defined(_WIN64)
#include "cgame_mp/cg_refdef_store.h"
#endif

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

enum demoFreeCameraMode
{
	DEMO_FREECAM_MODE_FIRST = 0,
	DEMO_FREECAM_MODE_FREEROAM = 0,
	DEMO_FREECAM_MODE_EDIT = 1,
	DEMO_FREECAM_MODE_DOLLY = 2,
	DEMO_FREECAM_MODE_LAST = 2,
	DEMO_FREECAM_MODE_COUNT = 3,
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

// The match state in the snapshot and the client's parse ring (server PDB).
struct ArchivedMatchState
{
	int matchUIVisibilityFlags;
	int bombTimer[2];
	int roundsPlayed;
	int worldFields[8];
};

struct MatchState
{
	int index;
	ArchivedMatchState archivedState;
	unsigned char unknown34[0x80 - 0x34];  // unarchivedState and padding
};
static_assert(sizeof(MatchState) == 0x80, "MatchState");
static_assert(__builtin_offsetof(MatchState, archivedState.bombTimer) == 8, "MatchState.archivedState.bombTimer");

// The part of demoMain the snapshot readers keep (0x71680 bytes, no pointers: the same in every build).
struct demoSnapshotData
{
	int messageNum;
	int serverCommandNum;
	int deltaNum;
	int serverTime;
	int physicsTime;
	int snapFlags;
	unsigned char unknown18[0x80 - 0x18];
	MatchState matchState;
	playerState_s ps[18];
	entityState_s ent[1024];
	int entClientMask[1024][2];
	int prevNumEntities;
	clientState_s client[18];
	int prevNumClients;
	actorState_s actor[32];
	int prevNumActors;
	unsigned char unknown71660[0x71680 - 0x71660];  // to the PDB's size (the struct is 128-aligned there)
};
static_assert(__builtin_offsetof(demoSnapshotData, matchState) == 0x80, "demoSnapshotData.matchState");
static_assert(__builtin_offsetof(demoSnapshotData, ps) == 0x100, "demoSnapshotData.ps");
static_assert(sizeof(demoSnapshotData) == 0x71680, "demoSnapshotData");
static_assert(__builtin_offsetof(demoSnapshotData, entClientMask) == 0x6D590, "demoSnapshotData.entClientMask");
static_assert(__builtin_offsetof(demoSnapshotData, client) == 0x6F598, "demoSnapshotData.client");
static_assert(__builtin_offsetof(demoSnapshotData, actor) == 0x709DC, "demoSnapshotData.actor");
static_assert(__builtin_offsetof(demoSnapshotData, prevNumActors) == 0x7165C, "demoSnapshotData.prevNumActors");

struct msg_bookmark_t
{
	int overflowed;
	int cursize;
	int bit;
	int lastEntityRef;
	int readcount;
	unsigned char bitByte;
};
static_assert(sizeof(msg_bookmark_t) == 0x18, "msg_bookmark_t");

struct demoKeyFrame
{
	int keyframeBufferStart;
	int demoFileMemoryBlockStart;
	int keyframeSnapshotTime;
	int keyframeClipServerTime;
	int firstCmdSequence;
	int size;
	msg_bookmark_t msgBookmark;
};
static_assert(sizeof(demoKeyFrame) == 0x30, "demoKeyFrame");
static_assert(__builtin_offsetof(demoKeyFrame, keyframeSnapshotTime) == 8, "demoKeyFrame.keyframeSnapshotTime");
static_assert(__builtin_offsetof(demoKeyFrame, msgBookmark) == 0x18, "demoKeyFrame.msgBookmark");

// A camera on a dolly camera's track (0x60 bytes in both builds).
enum demoDollyCameraTimeScaleMode
{
	DEMO_DOLLYCAM_TIMESCALE_MODE_MANUAL = 0,
	DEMO_DOLLYCAM_TIMESCALE_MODE_LINEAR = 1,
	DEMO_DOLLYCAM_TIMESCALE_MODE_FIXED = 2,
};
struct demoDollyCameraMarker
{
	int time;
	unsigned char glowFXValue;
	vec3_t origin;
	vec3_t forward;
	demoDollyCameraTimeScaleMode timeScaleMode;
	float timeScaleValue;
	unsigned int cameraHeadFxHandle;
	unsigned int cameraGlowFxHandle;
	demoKeyFrame keyFrame;
};
static_assert(sizeof(demoDollyCameraMarker) == 0x60, "demoDollyCameraMarker");


struct demoTaggedPlayers
{
	int count;
	int playerIndex[30];
};
static_assert(sizeof(demoTaggedPlayers) == 0x7C, "demoTaggedPlayers");

// demo/demo_playback.cpp: what a film's footer says about it (server PDB; the Store lays it out the same).
struct demoDefaultMetaInfo
{
	demoTaggedPlayers taggedPlayers;
	char gameType[256];
	char mapName[256];
	char zmGameModeGroup[256];
	char zmMapStartLoc[256];
	char authorName[32];
	char name[22];
	bool isModifiedName;
	char description[64];
	bool isModifiedDescription;
	unsigned long long originalFileID;
	unsigned int createTime;
};
static_assert(sizeof(demoDefaultMetaInfo) == 0x508, "demoDefaultMetaInfo");
static_assert(__builtin_offsetof(demoDefaultMetaInfo, createTime) == 0x500, "demoDefaultMetaInfo");

struct clipSegment
{
	char name[48];
	int clipBufferIndex;
	int size;
	int transition;  // demoClipTransition
	int duration;
	int thumbnailImageSize;
	unsigned char thumbnailImageBuf[65536];
	int highlightReelPriority;
	unsigned int bookmarks[79];
	demoTaggedPlayers taggedPlayers;
};
static_assert(sizeof(clipSegment) == 0x10200, "clipSegment");
static_assert(__builtin_offsetof(clipSegment, transition) == 0x38, "clipSegment.transition");
static_assert(__builtin_offsetof(clipSegment, duration) == 0x3C, "clipSegment.duration");
static_assert(__builtin_offsetof(clipSegment, highlightReelPriority) == 0x10044, "clipSegment.highlightReelPriority");
static_assert(__builtin_offsetof(clipSegment, taggedPlayers) == 0x10184, "clipSegment.taggedPlayers");

// Demo playback's state (0x26A980 bytes on the server); only the fields reconstructed code reads. The Store's
// revision has the free camera's lock 0x80 bytes further on (its CL_CreateCmd 140194E20).
enum demoInformationScreenTypes
{
	DEMO_INFORMATION_SCREEN_NONE,
	DEMO_INFORMATION_SCREEN_FILM_START_SCREEN_FADE_IN,
	DEMO_INFORMATION_SCREEN_FILM_START_SCREEN_FADE_OUT,
	DEMO_INFORMATION_SCREEN_TRANSITION,
	DEMO_INFORMATION_SCREEN_WAITING_FOR_DOWNLOAD,
};

struct buttonHoldCmd
{
	bool active;
	int key;
	int activatedTime;
};

struct demoPlayback
{
	bool overridePause;
	float timeScale;
	float fov;
	int highlightReelPriority;
	bool jumpTimeFlag;
	bool switchedPlayers;
	bool forceKeyframe;
	bool waitingForDownloadData;
	bool requestedForScreenshotCapture;
#if defined(_WIN64)
	demoInformationScreenTypes informationScreenType;
	int informationScreenActivateTime;
	bool informationScreenActive;
	buttonHoldCmd holdCmd;
	unsigned char unknown30[0x64 - 0x30];
	int thumbnailImageSize;  // Demo_SaveScreenshotSuccessful 1405DC910
	unsigned char thumbnailImageBuf[65536];
	unsigned char unknown10068[0x60580 - 0x10068];
	unsigned char *keyframeBuf;
	demoKeyFrame keyFrame[250];
	msg_t keyframeMsg;
	int keyframeIndex;
	int keyframeBufferIndex;
	int lastProcessedCmd;
	bool keyframeGenerated;
	int lastJumpedKeyframe;
	int keyframeJumpCount;
	float actorAnimTimeAtJump[32];
	float actorCorpseAnimTimeAtJump[8];
	int actorCorpseOutOfSyncUseCount[8];
	bool completed;  // the Store's hide flags are 0x10 further on (Demo_HiResScreenshotInternal)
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
	demoFreeCameraMode freeCameraMode;
	unsigned char unknownD4C08[8];
	refdef_t refdef;
	vec3_t freeCameraOrigin;
	vec3_t freeCameraAngles;
	vec3_t freeCameraVelocity;
	unsigned char unknownEBD14[0xEBD34 - 0xEBD14];
#else
	unsigned char unknownD4C04[0xEBCB4 - 0xD4C04];
#endif
	int freeCameraLockedEntity;
	bool freeCameraLockedOnEntityActive;
#if defined(_WIN64)
	unsigned char unknownEBD39[0xED4C8 - 0xEBD39];
	demoDollyCameraMarker dollyCamMarkers[50];
	unsigned int ghostDollyCameraHeadFxHandle;
	unsigned int ghostDollyCameraGlowFxHandle;
	int dollyCamMarkerCount;  // Demo_GetTimeScaleModeNameForDollyCamMarker 1405F6F10
	int dollyCamKeyframeBufferIndex;
	int highlightedDollyCamMarker;
	bool repositioningDollyCamMarker;
	bool cancelRepositioning;
	int gameExtraCamActiveState;
	vec3_t gameExtraCamOrigin;
	vec3_t gameExtraCamAngles;
	vec3_t clipCameraOrigin;
	vec3_t clipCameraAngles;
	unsigned char unknownEE7D4[0xEE7F0 - 0xEE7D4];
	bool clipPausedState;
	unsigned char unknownEE7F1[0xEE828 - 0xEE7F1];
	msg_t clipRecordingMsg;  // Demo_ReadPacketEntities 1405EB2A0 writes the clip being recorded here
	int prevClipRecordBufIndex;
	int clipRecordBufIndex;
	unsigned char *mainClipRecordingBuf;  // Demo_Load 1405DF421 reads a previewed clip from it
	unsigned char *clipMergeBuf;
	unsigned char unknownEE878[0xFE878 - 0xEE878];  // subClipRecordingBuf
	playerState_s clipRecordPS;
	unsigned char unknown101280[0x101298 - 0x101280];
	demoDefaultMetaInfo clipRecordInfo;
	bool forceWriteClipCommands;
	int clipState;           // demoClipState: 2 is DEMO_CLIP_RECORD_CONTINUOUS
	int clipTime;
	int clipServerTime;
	int prevClipTime;
	int originalFilmTime;    // Demo_ParseSnapshot 1405ED55A
	bool clipModified;
	bool pendingSegmentSave;
	bool previewAllSegments;
	bool cancelPreview;
	bool forceTeleportClipCamera;
	clipSegment segments[20];
	int segmentCount;
	int segmentGameStateSize;
	int clipPreviewBufferIndex;  // Demo_Load 1405DF41A
	int clipPreviewSegmentNumber;
	unsigned char unknown243FD0[0x26A998 - 0x243FD0];
	bool creatingHighlightReelKillcam;  // CG_PredictPlayerState_Internal 140123B22
#endif
};

static_assert(__builtin_offsetof(demoPlayback, timeScale) == 4, "demoPlayback.timeScale");
static_assert(__builtin_offsetof(demoPlayback, fov) == 8, "demoPlayback.fov");
static_assert(__builtin_offsetof(demoPlayback, switchedPlayers) == 0x11, "demoPlayback.switchedPlayers");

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

struct demoConnectedPlayers
{
	unsigned char playerIndex;
	ClientNum_t clientNum;
	unsigned long long xuid;
	int connectTime;
	int disconnectTime;
	int assignedTeam;     // team_t
	int assignedFFATeam;  // ffa_team_t
	unsigned long long leagueTeamID;
	unsigned long long leagueSubdivisionID;
};
static_assert(sizeof(demoConnectedPlayers) == 0x30, "demoConnectedPlayers");

struct demoDefaultBookmark
{
	unsigned int type : 7;
	unsigned int entityNumber : 10;
	unsigned int clientNum1 : 5;
	unsigned int clientNum2 : 5;
	unsigned int actorNum : 5;
	unsigned int eType : 5;
	unsigned int roundNumber : 8;
	unsigned int overrideEntityCamera : 1;
	unsigned int scoreEventPriority : 7;
	int time;
	int entBirthTime;
};
static_assert(sizeof(demoDefaultBookmark) == 0x10, "demoDefaultBookmark");

struct demoHeliPatches
{
	int brushmodel;
	vec3_t origin;
	unsigned short targetname;
	int enabled;
};
static_assert(sizeof(demoHeliPatches) == 0x18, "demoHeliPatches");

// qcommon/cm_load.cpp: the helicopter height-lock patches Demo_ReadFooter copies a film's into (32 on the server).
struct heli_height_lock_patches_t
{
	int brushmodel;
	vec3_t origin;
	unsigned short targetname;
	int enabled;
};
static_assert(sizeof(heli_height_lock_patches_t) == 0x18, "heli_height_lock_patches_t");
extern heli_height_lock_patches_t heli_height_lock_patches[32];
extern int num_heli_height_lock_patches;

struct demoFooter
{
	int version;
	int startTime;
	int endTime;
	demoDefaultMetaInfo info;
	int numConnectedPlayers;
	demoConnectedPlayers connectedPlayers[50];
	int numDefaultBookmarks;
	demoDefaultBookmark defaultBookmarks[2500];
	int numHeliPatches;
	demoHeliPatches heliPatches[32];
};
static_assert(sizeof(demoFooter) == 0xADC8, "demoFooter");
static_assert(__builtin_offsetof(demoFooter, numDefaultBookmarks) == 0xE80, "demoFooter");
static_assert(__builtin_offsetof(demoFooter, heliPatches) == 0xAAC8, "demoFooter");

// A compressed block of a film as Demo_Load reads it.
struct demoMemBlock
{
	int compressedSize;
	int uncompressedSize;
	unsigned char compressedMsgBuf[65536];
};
static_assert(sizeof(demoMemBlock) == 0x10008, "demoMemBlock");

struct demoMain
{
	char demoName[128];
	int demoFileHandle;
#if defined(_WIN64)
	int unknown84;
#endif
	demoState state;
#if defined(_WIN64)
	unsigned char playbackMode;
	// Store-specific flags (names made up from Demo_Frame, Demo_End and their callers).
	bool jumpToStart;
	bool shortIntro;
	bool jumpToStartIssued;
	bool endFlag;
	unsigned char unknown91[0x98 - 0x91];
	msg_t msg;                       // Demo_Load 1405DF380 sets it up over msgBuf0
	unsigned char msgBuf0[65536];
	unsigned char msgBuf1[65536];    // Demo_ReadFooter 1405EE2A0 decompresses the footer here
	bool msgBufFlag;
	volatile int totalSize;          // Demo_Load adds the bytes it reads (lock xadd at 1405DF516)
	int loadedTime;
	demoHeader header;  // Store: 1425A3280 + 0x200DC (version at 1425C335C)
	demoFooter footer;  // 1425C3378
	unsigned char unknown2AEC0[0x2AEE8 - 0x2AEC0];
	bool shutdownInProgress;  // Demo_IsTimeStopped 1405E07E0
	unsigned char unknown2AEE9[0x2AEEC - 0x2AEE9];
	int gameStateMessageSequence;
	int lastProcessedTime;
	int lastProcessedMsgNum;
	int lastReliableCommandRecorded[18];
	unsigned char unknown2AF40[0x2AF80 - 0x2AF40];
#else
	unsigned char unknown88[0x200C8 - 0x88];
	demoHeader header;
	unsigned char unknown200E0[0x2AF80 - 0x200E0];
#endif
	demoSnapshotData snapshot;
	int prevNumParsedEntities;
	int prevNumParsedClients;
	int prevNumParsedActors;
	int playerSessionState[18];
	vec3_t intermissionPointOrigin;
	vec3_t intermissionPointAngles;
	unsigned char unknown9C66C[0x9C674 - 0x9C66C];
	unsigned char spawnDebugBuffer[16384];
	int spawnDebugBufferPos;
#if defined(_WIN64)
	demoMemBlock memBlock;  // 1426438F8
#else
	unsigned char unknownA0678[0xB0680 - 0xA0678];  // memBlock
#endif
	demoPlayback *playback;
	bool playbackInited;
};
#if defined(_WIN64)
static_assert(__builtin_offsetof(demoPlayback, forceKeyframe) == 0x12, "demoPlayback.forceKeyframe (Store)");
static_assert(__builtin_offsetof(demoMain, playbackMode) == 0x8C, "demoMain.playbackMode");
static_assert(__builtin_offsetof(demoMain, endFlag) == 0x90, "demoMain.endFlag");
static_assert(__builtin_offsetof(demoPlayback, informationScreenType) == 0x18, "demoPlayback.informationScreenType");
static_assert(__builtin_offsetof(demoPlayback, informationScreenActive) == 0x20, "demoPlayback.informationScreenActive");
static_assert(__builtin_offsetof(demoPlayback, holdCmd) == 0x24, "demoPlayback.holdCmd");
static_assert(__builtin_offsetof(demoPlayback, cancelRepositioning) == 0xEE79D, "demoPlayback.cancelRepositioning");
static_assert(__builtin_offsetof(demoPlayback, thumbnailImageSize) == 0x64, "demoPlayback.thumbnailImageSize");
static_assert(__builtin_offsetof(demoPlayback, thumbnailImageBuf) == 0x68, "demoPlayback.thumbnailImageBuf");
static_assert(__builtin_offsetof(demoPlayback, keyframeBuf) == 0x60580, "demoPlayback.keyframeBuf (Store)");
static_assert(__builtin_offsetof(demoMain, lastProcessedTime) == 0x2AEF0, "demoMain.lastProcessedTime (Store)");
static_assert(__builtin_offsetof(demoMain, state) == 0x88, "demoMain.state (Store)");
static_assert(__builtin_offsetof(demoMain, header) == 0x200DC, "demoMain.header (Store)");
static_assert(__builtin_offsetof(demoMain, msg) == 0x98, "demoMain.msg (Store)");
static_assert(__builtin_offsetof(demoMain, msgBuf0) == 0xD0, "demoMain.msgBuf0 (Store)");
static_assert(__builtin_offsetof(demoMain, msgBuf1) == 0x100D0, "demoMain.msgBuf1 (Store)");
static_assert(__builtin_offsetof(demoMain, totalSize) == 0x200D4, "demoMain.totalSize (Store)");
static_assert(__builtin_offsetof(demoMain, footer) == 0x200F8, "demoMain.footer (Store)");
static_assert(__builtin_offsetof(demoMain, memBlock) == 0xA0678, "demoMain.memBlock (Store)");
static_assert(__builtin_offsetof(demoHeader, version) == 0, "demoHeader.version");
static_assert(__builtin_offsetof(demoMain, playbackInited) == 0xB0688, "demoMain.playbackInited (Store)");
static_assert(__builtin_offsetof(demoMain, gameStateMessageSequence) == 0x2AEEC, "demoMain.gameStateMessageSequence");
static_assert(__builtin_offsetof(demoMain, lastProcessedMsgNum) == 0x2AEF4, "demoMain.lastProcessedMsgNum");
static_assert(__builtin_offsetof(demoMain, lastReliableCommandRecorded) == 0x2AEF8, "demoMain.lastReliableCommandRecorded");
static_assert(__builtin_offsetof(demoMain, snapshot) == 0x2AF80, "demoMain.snapshot (Store)");  // ent at 1425FD790
static_assert(__builtin_offsetof(demoMain, prevNumParsedEntities) == 0x9C600, "demoMain.prevNumParsedEntities (Store)");
static_assert(__builtin_offsetof(demoMain, spawnDebugBufferPos) == 0xA0674, "demoMain.spawnDebugBufferPos (Store)");
static_assert(__builtin_offsetof(demoPlayback, clipRecordPS) == 0xFE878, "demoPlayback.clipRecordPS (Store)");
static_assert(__builtin_offsetof(demoPlayback, clipRecordingMsg) == 0xEE828, "demoPlayback.clipRecordingMsg (Store)");
static_assert(__builtin_offsetof(demoPlayback, thumbnailImageSize) == 0x64, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoPlayback, keyframeBuf) == 0x60580, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoPlayback, keyframeMsg) == 0x63468, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoPlayback, freeCameraAngles) == 0xEBCFC, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoPlayback, gameExtraCamActiveState) == 0xEE7A0, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoPlayback, clipRecordInfo) == 0x101298, "demoPlayback.clipRecordInfo (Store)");
static_assert(__builtin_offsetof(demoPlayback, segments) == 0x1017C0, "demoPlayback.segments (Store)");
static_assert(__builtin_offsetof(demoPlayback, clipState) == 0x1017A4, "demoPlayback.clipState (Store)");
static_assert(__builtin_offsetof(demoPlayback, highlightedDollyCamMarker) == 0xEE798, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoPlayback, repositioningDollyCamMarker) == 0xEE79C, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoPlayback, dollyCamMarkerCount) == 0xEE790, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoPlayback, keyFrame) == 0x60588, "demoPlayback.keyFrame");
static_assert(__builtin_offsetof(demoPlayback, keyframeMsg) == 0x63468, "demoPlayback.keyframeMsg");
static_assert(__builtin_offsetof(demoPlayback, keyframeIndex) == 0x634A0, "demoPlayback.keyframeIndex");
static_assert(__builtin_offsetof(demoPlayback, keyframeBufferIndex) == 0x634A4, "demoPlayback.keyframeBufferIndex");
static_assert(__builtin_offsetof(demoPlayback, lastProcessedCmd) == 0x634A8, "demoPlayback.lastProcessedCmd");
static_assert(__builtin_offsetof(demoPlayback, keyframeGenerated) == 0x634AC, "demoPlayback.keyframeGenerated");
static_assert(__builtin_offsetof(demoPlayback, lastJumpedKeyframe) == 0x634B0, "demoPlayback.lastJumpedKeyframe");
static_assert(__builtin_offsetof(demoPlayback, keyframeJumpCount) == 0x634B4, "demoPlayback.keyframeJumpCount");
static_assert(__builtin_offsetof(demoPlayback, forceWriteClipCommands) == 0x1017A0, "demoPlayback.forceWriteClipCommands");
static_assert(__builtin_offsetof(demoPlayback, actorAnimTimeAtJump) == 0x634B8, "demoPlayback.actorAnimTimeAtJump");
static_assert(__builtin_offsetof(demoPlayback, actorCorpseAnimTimeAtJump) == 0x63538, "demoPlayback.actorCorpseAnimTimeAtJump");
static_assert(__builtin_offsetof(demoPlayback, actorCorpseOutOfSyncUseCount) == 0x63558, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoPlayback, completed) == 0x63578, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoPlayback, clipPausedState) == 0xEE7F0, "demoPlayback (Store)");
static_assert(__builtin_offsetof(demoMain, shutdownInProgress) == 0x2AEE8, "demoMain (Store)");
static_assert(__builtin_offsetof(demoPlayback, prevSnapshot) == 0x63580, "demoPlayback.prevSnapshot (Store)");
// Demo_SwitchCameraMode 1405CEC10 and Demo_SwitchFreeCamMode 1405CEDB0
static_assert(__builtin_offsetof(demoPlayback, refdef.vieworg) == 0xD4C44, "demoPlayback.refdef.vieworg");
static_assert(__builtin_offsetof(demoPlayback, refdef.viewaxis) == 0xD4C54, "demoPlayback.refdef.viewaxis");
static_assert(__builtin_offsetof(demoPlayback, freeCameraOrigin) == 0xEBCF0, "demoPlayback.freeCameraOrigin");
static_assert(__builtin_offsetof(demoPlayback, freeCameraAngles) == 0xEBCFC, "demoPlayback.freeCameraAngles");
static_assert(__builtin_offsetof(demoPlayback, freeCameraVelocity) == 0xEBD08, "demoPlayback.freeCameraVelocity");
static_assert(__builtin_offsetof(demoPlayback, gameExtraCamActiveState) == 0xEE7A0, "demoPlayback.gameExtraCamActiveState");
static_assert(__builtin_offsetof(demoPlayback, gameExtraCamOrigin) == 0xEE7A4, "demoPlayback.gameExtraCamOrigin");
static_assert(__builtin_offsetof(demoPlayback, gameExtraCamAngles) == 0xEE7B0, "demoPlayback.gameExtraCamAngles");
static_assert(__builtin_offsetof(demoPlayback, clipCameraOrigin) == 0xEE7BC, "demoPlayback.clipCameraOrigin");
static_assert(__builtin_offsetof(demoPlayback, clipCameraAngles) == 0xEE7C8, "demoPlayback.clipCameraAngles");
// Demo_SwitchFreeCamMode 1405CEDB0 cycles the PDB's freeCameraMode through free roam, edit and dolly.
static_assert(__builtin_offsetof(demoPlayback, freeCameraMode) == 0xD4C04, "demoPlayback.freeCameraMode (Store)");
static_assert(__builtin_offsetof(demoPlayback, cameraMode) == 0xD4C00, "demoPlayback.cameraMode (Store)");
static_assert(__builtin_offsetof(demoPlayback, originalFilmTime) == 0x1017B4, "demoPlayback.originalFilmTime (Store)");
static_assert(__builtin_offsetof(demoPlayback, mainClipRecordingBuf) == 0xEE868, "demoPlayback.mainClipRecordingBuf (Store)");
static_assert(__builtin_offsetof(demoPlayback, clipPreviewBufferIndex) == 0x243FC8, "demoPlayback.clipPreviewBufferIndex (Store)");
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

static_assert(__builtin_offsetof(demoMain, playerSessionState) == 0x9C60C, "demoMain.playerSessionState");
static_assert(__builtin_offsetof(demoMain, intermissionPointOrigin) == 0x9C654, "demoMain.intermissionPointOrigin");
static_assert(__builtin_offsetof(demoMain, intermissionPointAngles) == 0x9C660, "demoMain.intermissionPointAngles");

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
bool Demo_IsEnabled();
void Demo_WriteClipCommandsInternal(LocalClientNum_t localClientNum, msg_t *msg, bool setClipRecordParams);
void Demo_GenerateUncompressedSnapshot(LocalClientNum_t localClientNum, msg_t *msg, demoSnapshotData *snapshotData, bool writeAllPlayerStates);
bool Demo_ShouldGenerateKeyFrameSnapshot(LocalClientNum_t localClientNum, int time);
void Demo_GenerateKeyFrameSnapshot(LocalClientNum_t localClientNum, demoSnapshotData *snapshot);
void Demo_SetDefaultClient(LocalClientNum_t localClientNum, ClientNum_t defaultClient);
void Demo_SetupPlaybackForClient(LocalClientNum_t localClientNum, playerState_s *ps);
void Demo_ParseSnapshot(LocalClientNum_t localClientNum, msg_t *msg);
void Demo_Load();
bool Demo_IsClipPreviewRunning();
bool Demo_SwitchPlayerInternal(LocalClientNum_t localClientNum, bool reverse, int clientNum, bool forceToLivePlayer);
void Demo_SetupForPlayerSwitch(LocalClientNum_t localClientNum);
extern clientState_s demo_defaultClientState;
extern actorState_s demo_defaultActorState;
bool Demo_ReadFooter(char *name, int handle);
char *Demo_GetSegmentInformation(int index, const char *what);

#if defined(_WIN64)
// The Store reads a film from a copy of the whole file in memory (name made up, like its fields): Demo_Load and
// Demo_ReadFooter take the server's Demo_Read and Demo_SeekFile calls inlined as reads at readPos. Only these three
// fields are known. demo_playback.cpp declares it (s_demoFileBuffer, 14438BBC0).
struct demoFileBuffer_t
{
	unsigned char *buffer;
	int size;
	int readPos;
};


void Demo_Frame(int msec, int scaledMsec);
void Demo_End(bool endFlag);
#endif
// glass/glass_client.cpp: the Store's copy takes an unused first argument, as GlassesClient_ParseSnapshot does
void GlassCl_WriteDemoSnapshot(int unused, msg_t *msg);
bool Demo_IsPlaybackInited();
bool Demo_IsThirdPersonCamera();
bool Demo_IsAnyFreeMoveCamera();
bool Demo_IsFreeCameraLockedOnEntity();
void Demo_ClampViewAngleForLockedOnEntity(LocalClientNum_t localClientNum);
