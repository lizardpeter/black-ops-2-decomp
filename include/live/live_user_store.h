// live/live_win.cpp, live/live.cpp: whether a controller's user is signed in, as the Store builds inline it.
#pragma once
#ifdef T6_STORE
#include "live/live.h"

void *dwGetTwitchService(int controllerIndex);  // the service Live_IsUserSignedInToDemonware asks
int bdLobbyService_getStatus(void *service);    // name made up: 2 when connected

// 0068DD90  live/live_dedicated.cpp:896 (inlined)
static inline bool Live_Base_IsConnectedInline(ControllerIndex_t controllerIndex)
{
	return s_winUserData[controllerIndex].signInState > 0;
}

// 008C9A70  live/live.cpp:788 (inlined). The lobby's state is 8 bytes before each controller's s_winUserData record
// (store_primaryDemonwareState for controller 0): the record's true start isn't mapped, so it is read at that offset.
static inline bool Live_IsUserSignedInToDemonware(ControllerIndex_t controllerIndex)
{
	if (s_winUserData[controllerIndex].signInState != 2)
		return false;
	if (reinterpret_cast<const int *>(&s_winUserData[controllerIndex])[-2] != 6)
		return false;
	return bdLobbyService_getStatus(dwGetTwitchService(controllerIndex)) == 2;
}
#endif
