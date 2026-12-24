// client/cl_main.cpp's functions the Store's client code shares.
#pragma once
#ifdef T6_STORE
#include "client/client.h"

void CL_Disconnect(LocalClientNum_t localClientNum, bool deactivateClient);
void CL_LocalClient_SetActive(LocalClientNum_t localClientNum, bool active);  // splitscreen.cpp
extern "C" void StoreSetControllerInUse(ControllerIndex_t controller, bool inUse);  // Com_LocalClient_SetBeingUsed

// 006B5E60  qcommon/com_clients.cpp (inlined)
inline void Com_LocalClient_SetPrimary(LocalClientNum_t localClientNum)
{
	primaryLocalClient = localClientNum;
}
#endif
