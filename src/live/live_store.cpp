// live/live.cpp, live/live_win.cpp, live/live_storage_pub.cpp, live/live_mtx.cpp (Store builds)
#define T6_SOURCE "live/live.cpp"
#ifdef T6_STORE

#include <stdlib.h>

#include "client/client.h"
#include "client_mp/party.h"
#include "live/live_stats_store.h"

extern PartyData_s g_lobbyData;
extern const dvar_t *volatile sv_running;
extern bool s_joinSessionPopupOpen;  // name made up: Session_CloseJoinSessionPopup clears it
extern "C" int store_uiRefresh_versionPatch;  // s_ffotdVersion

void LUI_ClosePopup(LocalClientNum_t localClientNum, const char *popup);
bool Com_IsRunningMenuLevel(const char *name);
const char *Cmd_Argv(int argIndex);

// live/live_mtx.cpp: the micro-transactions' items, a bit each
extern const dvar_t *tu8_mtx_enabled;
extern unsigned int s_mtxServerBits[2];                 // names made up: an item is there for everybody,
extern unsigned int s_mtxClientBits[MAX_LOCAL_CLIENTS][2];  // or for a controller's user

// 006B60F0  qcommon/com_clients.cpp:461 (inlined)
static inline LocalClientNum_t ControllerIndex_GetLocalClientNumInline(ControllerIndex_t controllerIndex)
{
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (clientGameStates[i].controllerIndex == controllerIndex)
			return clientGameStates[i].localClientNum;
	}
	return INVALID_LOCAL_CLIENT;
}

// 008C9AE0  live/live.cpp:916 (1405723F0)
void Live_CloseAllBusyPopups_f()
{
	LUI_ClosePopup(LOCAL_CLIENT_0, "popup_connectingdw");
	LUI_ClosePopup(LOCAL_CLIENT_0, "popup_gettingdata");
	s_joinSessionPopupOpen = false;  // Session_CloseJoinSessionPopup, inlined
	const ControllerIndex_t controllerIndex =
	    clientGameStates[0].localClientNum == LOCAL_CLIENT_0 ? clientGameStates[0].controllerIndex : (ControllerIndex_t)-1;
	LUI_ClosePopup(ControllerIndex_GetLocalClientNumInline(controllerIndex), "popup_joinsession");
}

// 008C9D20  live/live.cpp:1396 (140572E60)
int Live_IsAnyUserInGame()
{
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		const LocalClientNum_t localClientNum = ControllerIndex_GetLocalClientNumInline((ControllerIndex_t)i);
		if (localClientNum > INVALID_LOCAL_CLIENT && (clientUIActives[localClientNum].flags >> 5 & 1))
			return 1;
	}
	return 0;
}

// 008EE1D0  live/live_win.cpp:484 (1405B27D0)
bool IsServerRunning()
{
	if (Store_DvarGetBool(sv_running))
		return !Com_IsRunningMenuLevel(nullptr);
	return g_lobbyData.areWeHost && g_lobbyData.hostData.readyToStart;
}

// 008EBF60  live/live_storage_pub.cpp:1284 (1405B0230)
void LiveStorage_SetFFOTDVersion_f() { store_uiRefresh_versionPatch = atoi(Cmd_Argv(1)); }

// 1403A7400, not in the server: whether an item is unlocked for anybody at this machine
extern "C" bool HasMTX(int mtx)
{
	if (Store_DvarGetInt(tu8_mtx_enabled) <= 0 || mtx == -1)
		return false;
	const unsigned int bit = 1u << (mtx & 31);
	if (s_mtxServerBits[mtx >> 5] & bit)
		return true;
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (s_mtxClientBits[i][mtx >> 5] & bit)
			return true;
	}
	return false;
}
#endif
