// qcommon/com_clients.cpp (CoDMPServer_PC: com_clients.obj)
//
// The local clients: which controller each one uses and what it last gave input with. The Store build also inlines
// many of these queries into their callers.
#define T6_ASSERT_DIR "c:\\t6\\code\\src\\qcommon\\"
#define T6_ASSERT_FILE T6_ASSERT_DIR "com_clients.cpp"
#define T6_SOURCE "qcommon/com_clients.cpp"

#include "win32/win_gamepad.h"
#include "t6_assert.h"
#include "t6_static.h"
#include "qcommon/qcommon.h"
#include "win32/win_shared.h"

void CG_UpdateVehicleBindings(LocalClientNum_t localClientNum);  // cgame/cg_camera.cpp

T6_GLOBAL ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
T6_GLOBAL LocalClientNum_t primaryLocalClient;

// 006B5C90  qcommon/com_clients.cpp:190
UIContextIndex_t Com_LocalClient_GetUIContextIndex(LocalClientNum_t localClientNum)
{
	bcassert_at(191, localClientNum, MAX_LOCAL_CLIENTS);
	assert_at(192, clientGameStates[localClientNum].localClientNum == localClientNum);
	if (clientGameStates[localClientNum].localClientNum != localClientNum)
		return INVALID_UI_CONTEXT;
	return clientGameStates[localClientNum].uiContextIndex;
}

// 006B5D10  qcommon/com_clients.cpp:201
ControllerIndex_t Com_LocalClient_GetControllerIndex(LocalClientNum_t localClientNum)
{
	bcassert_at(202, localClientNum, MAX_LOCAL_CLIENTS);
	assert_at(203, clientGameStates[localClientNum].localClientNum == localClientNum);
	if (clientGameStates[localClientNum].localClientNum != localClientNum)
		return INVALID_CONTROLLER_PORT;
	return clientGameStates[localClientNum].controllerIndex;
}

// 006B60F0  qcommon/com_clients.cpp:461
LocalClientNum_t Com_ControllerIndex_GetLocalClientNum(ControllerIndex_t controllerIndex)
{
	bcassert_at(463, controllerIndex, MAX_GPAD_COUNT);
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (clientGameStates[i].controllerIndex == controllerIndex)
			return clientGameStates[i].localClientNum;
	}
	return INVALID_LOCAL_CLIENT;
}

// 006B6160  qcommon/com_clients.cpp:489
netsrc_t Com_ControllerIndex_GetNetworkID(ControllerIndex_t controllerIndex)
{
	bcassert_at(491, controllerIndex, MAX_GPAD_COUNT);
	for (int i = 0; i < MAX_LOCAL_CLIENTS; ++i)
	{
		if (clientGameStates[i].controllerIndex == controllerIndex)
			return clientGameStates[i].networkID;
	}
	return NS_PACKET;
}

// 006B5EC0  qcommon/com_clients.cpp:265
LocalClientNum_t Com_LocalClients_GetPrimary()
{
	assertf_at(267, primaryLocalClient != INVALID_LOCAL_CLIENT, "%s",
	           "Someone asked for the primary client and it was not set\n");
	return primaryLocalClient;
}

// 006B5F00  qcommon/com_clients.cpp:272
// The primary local client, or the first when none is set.
LocalClientNum_t Com_LocalClients_GetPrimaryDefault()
{
	return primaryLocalClient != INVALID_LOCAL_CLIENT ? primaryLocalClient : LOCAL_CLIENT_0;
}

#ifdef T6_STORE
// 006B5D90 (1403942D0)
netsrc_t Com_LocalClient_GetNetworkID(LocalClientNum_t localClientNum)
{
	const ClientGameState &client = clientGameStates[localClientNum];
	return client.localClientNum == localClientNum ? client.networkID : NS_PACKET;
}

// 006B5F10 (140394300)
bool Com_LocalClient_IsPrimary(LocalClientNum_t localClientNum)
{
	return localClientNum != INVALID_LOCAL_CLIENT && localClientNum == primaryLocalClient;
}

// 006B6030 (1403945F0)
bool Com_LocalClients_NoneBeingUsed()
{
	for (const ClientGameState &client : clientGameStates)
		if (client.flags & 1)
			return false;
	return true;
}

// 006B6240 (140394670). B0445: assumes the primary was already assigned.
ControllerIndex_t Com_ControllerIndexes_GetPrimary()
{
	return Com_LocalClient_GetControllerIndex(Com_LocalClients_GetPrimary());
}
#endif

// 006B6300  qcommon/com_clients.cpp:615
// A change of input device only takes after it has persisted for 200 ms. Switching to or from the gamepad rebinds the
// vehicle controls.
void Com_LocalClient_LastInput_Set(LocalClientNum_t localClientNum, LastInput_t lastInput)
{
	T6_STATIC int resetTime T6_AT("Com_LocalClient_LastInput_Set", "resetTime");

	if (clientGameStates[localClientNum].lastInput == lastInput)
	{
		resetTime = 0;
		return;
	}
	int now = Sys_Milliseconds();
	if (!resetTime)
	{
		resetTime = now + 200;
		return;
	}
	if (resetTime > now)
		return;
	LastInput_t previous = clientGameStates[localClientNum].lastInput;
	resetTime = 0;
	clientGameStates[localClientNum].lastInput = lastInput;
	if (previous == LAST_INPUT_GAMEPAD || lastInput == LAST_INPUT_GAMEPAD)
		CG_UpdateVehicleBindings(localClientNum);
}

// 006B6380  qcommon/com_clients.cpp:671
LastInput_t Com_LocalClient_LastInput_Get(LocalClientNum_t localClientNum)
{
	return clientGameStates[localClientNum].lastInput;
}
