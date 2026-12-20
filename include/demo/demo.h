// demo: demo recording and playback (demo_common.cpp and the files around it).
#pragma once

#include "qcommon/qcommon.h"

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
	unsigned char unknown6357B[0xD4C00 - 0x6357B];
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
	unsigned char unknownC[3];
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
	unsigned char unknown200F4[0xB0680 - 0x200F4];
#else
	unsigned char unknown88[0xB0680 - 0x88];
#endif
	demoPlayback *playback;
	bool playbackInited;
};
#if defined(_WIN64)
static_assert(__builtin_offsetof(demoMain, state) == 0x88, "demoMain.state (Store)");
static_assert(__builtin_offsetof(demoMain, header) == 0x200DC, "demoMain.header (Store)");
static_assert(__builtin_offsetof(demoHeader, version) == 0, "demoHeader.version");
static_assert(__builtin_offsetof(demoMain, playbackInited) == 0xB0688, "demoMain.playbackInited (Store)");
static_assert(__builtin_offsetof(demoPlayback, freeCameraLockedOnEntityActive) == 0xEBD38, "demoPlayback (Store)");
// Demo_HiResScreenshotInternal 1405DF940: +0x14 cleared after the capture, +0x6357A and +0x63579 saved, set, restored
static_assert(__builtin_offsetof(demoPlayback, hideGameHud) == 0x63579, "demoPlayback.hideGameHud (Store)");
#else
static_assert(__builtin_offsetof(demoMain, playbackInited) == 0xB0684, "demoMain.playbackInited");
static_assert(__builtin_offsetof(demoPlayback, freeCameraLockedOnEntityActive) == 0xEBCB8, "demoPlayback");
static_assert(__builtin_offsetof(demoPlayback, hideDemoHud) == 0x6356A, "demoPlayback.hideDemoHud");
#endif

extern demoMain demo;  // demo_common.cpp

bool Demo_IsPlaying();
bool Demo_IsPlaybackInited();
bool Demo_IsThirdPersonCamera();
bool Demo_IsAnyFreeMoveCamera();
bool Demo_IsFreeCameraLockedOnEntity();
void Demo_ClampViewAngleForLockedOnEntity(LocalClientNum_t localClientNum);
