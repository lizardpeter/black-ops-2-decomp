// client/splitscreen.cpp (CoDMPServer_PC: splitscreen.obj)
//
// Local clients for split screen. One local client in both builds: so far the checks the input code makes.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\client\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "splitscreen.cpp"
#define T6_SOURCE "client/splitscreen.cpp"

#include "t6_assert.h"
#include "client/client.h"

// 00982EE0  client/splitscreen.cpp:53 (inlined in the Store build)
bool CL_LocalClient_IsActive(LocalClientNum_t localClientNum)
{
	assertf_at(54, (localClientNum >= 0 && localClientNum < 1), "(localClientNum) = %i", localClientNum);
	return clientUIActives[localClientNum].flags & 1;
}

// 0080BBD0  client/splitscreen.cpp:101 (folded with an empty physics function on the server; inlined in the Store
// build): split screen is off in both
bool CL_SplitscreenEnabled()
{
	return false;
}

LocalClientNum_t Com_LocalClients_GetPrimaryDefault();  // qcommon/com_clients.cpp
int UI_IsFullscreen(LocalClientNum_t localClientNum);    // ui/ui_main.cpp

// 00982FA0  client/splitscreen.cpp:149
// Whether no local client is connected (at least connecting) and active; a full-screen menu counts as none.
bool CL_AllLocalClientsDisconnected()
{
	if (UI_IsFullscreen(Com_LocalClients_GetPrimaryDefault()))
		return true;
	for (int localClientNum = 0; localClientNum < MAX_LOCAL_CLIENTS; ++localClientNum)
	{
		if (CL_LocalClient_IsActive((LocalClientNum_t)localClientNum) &&
		    clientUIActives[localClientNum].connectionState >= CA_CONNECTING)
			return false;
	}
	return true;
}

// 009831B0  client/splitscreen.cpp:308 (inlined in the Store build)
// Whether no local client before this one is active.
bool CL_IsFirstActiveLocalClient(LocalClientNum_t localClientNum)
{
	bcassert_at(311, localClientNum, MAX_LOCAL_CLIENTS);
	for (int i = 0; i < localClientNum; i++)
	{
		if (CL_LocalClient_IsActive((LocalClientNum_t)i))
			return false;
	}
	return true;
}

#ifdef T6_STORE
#include "client/cl_main_store.h"
#include "live/live.h"
#include "universal/dvar.h"

extern const dvar_t *splitscreen_playerCount;
extern const dvar_t *player_name;
bool G_ExitAfterConnectPaths();

// 00983500  client/splitscreen.cpp:20 (1406F52E0, which cl_main_mp.cpp's Store code calls by that number)
void CL_LocalClient_SetActive(LocalClientNum_t localClientNum, bool active)
{
	if ((clientUIActives[localClientNum].flags & 1) == active)
		return;
	if (!active && clientUIActives[localClientNum].connectionState > CA_LOGO)
		CL_Disconnect(localClientNum, true);
	if (active)
		clientUIActives[localClientNum].flags |= 1;
	else
		clientUIActives[localClientNum].flags &= ~1;
	const int activeCount = clientUIActives[0].flags & 1;
	Dvar_SetInt(splitscreen_playerCount, activeCount > 1 ? activeCount : 1);
}

// 009834A0  client/splitscreen.cpp:390 (1406F5360): the signed-in player's name, or the player's own
const char *CL_ControllerIndex_GetUsername(ControllerIndex_t controllerIndex)
{
	if (!G_ExitAfterConnectPaths() &&
		((controllerIndex == CONTROLLER_INDEX_0 && !s_winUserData[controllerIndex].signInState) ||
			s_winUserData[controllerIndex].signInState > 0))
		return s_winUserData[controllerIndex].gamertag;
	if (!player_name)
		return "";
	if (player_name->type != DVAR_TYPE_ENUM)
		return player_name->current.string;
	return player_name->domain.enumeration.stringCount
		? player_name->domain.enumeration.strings[player_name->current.integer]
		: "";
}
#endif
