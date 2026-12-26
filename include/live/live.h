// live/: the parts other modules use.
#pragma once

#include "qcommon/qcommon.h"

struct SessionData;

// live_dedicated.cpp
bool Live_Base_IsConnected(const ControllerIndex_t controllerIndex);

// live_win.cpp
#ifdef T6_STORE
// The Store's per-controller Live user records (0x1170 bytes each; 143051578, named s_winUserData from the server's
// live_win.cpp): the sign-in state, the gamertag and the XUID, at the offsets CL_ParseGamestate 1401BA390,
// Live_ControllerIndex_GetClientName 1406F5360 and Com_Init 1403A06D0 read.
struct winUserData_t
{
	int signInState;
	unsigned char unknown4[0x111A - 4];
	char gamertag[32];
	unsigned char unknown113A[0x1140 - 0x113A];
	unsigned long long xuid;
	unsigned char unknown1148[0x1160 - 0x1148];
	int tier;  // Live_GetTier's
	unsigned char unknown1164[0x1170 - 0x1164];
};
static_assert(sizeof(winUserData_t) == 0x1170, "winUserData_t (Store)");
static_assert(__builtin_offsetof(winUserData_t, gamertag) == 0x111A, "winUserData_t.gamertag (Store)");
static_assert(__builtin_offsetof(winUserData_t, xuid) == 0x1140, "winUserData_t.xuid (Store)");
extern winUserData_t s_winUserData[4];
// The Store revision keeps the system UI's state per controller (CL_CreateCmd 140194E20 reads the first byte of a
// 0x24-byte record per controller); the server's is one flag.
struct LiveSystemUi
{
	bool active;
	bool uiActive;  // LUI_CoD_SetUIActive's
	float blur;     // LUI_CoD_BlurWorld's
	int keyCatcherSubscribers;  // LUI_CoD_AddKeyCatcherSubscriber's
	unsigned char unknownC[0x24 - 0xC];
};
static_assert(sizeof(LiveSystemUi) == 0x24 && __builtin_offsetof(LiveSystemUi, blur) == 4, "LiveSystemUi");
bool Live_IsSystemUiActive(ControllerIndex_t controllerIndex);
#else
bool Live_IsSystemUiActive();
#endif
bool Live_XUIDIsLocalPlayer(const unsigned __int64 xuid);

// live_sessions.cpp
ClientNum_t Session_FindRegisteredUser(const SessionData *session, unsigned __int64 xuid);
