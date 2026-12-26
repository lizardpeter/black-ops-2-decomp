// client_mp/cl_input_mp.cpp (CoDMPServer_PC: cl_input_mp.obj), the Store build's functions.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/cl_input_mp.cpp"

#include "client/client.h"

// 004FCA80  client_mp/cl_input_mp.cpp:49 (1401A3350): what a command takes from the client's state
void CL_FinishMove(LocalClientNum_t localClientNum, usercmd_s *cmd)
{
	clientActive_t *cl = CL_GetLocalClientGlobals(localClientNum);
	cmd->weapon = cl->cgameUserCmdWeapon;
	cmd->offHandWeapon = cl->cgameUserCmdOffHandWeapon;
	cmd->lastWeaponAltModeSwitch = cl->cgameUserCmdLastWeaponForAlt;
	cmd->serverTime = cl->serverTime;
	cmd->angles[0] = (int)((cl->viewangles.x + cl->cgameKickAngles.x) * (65536.0f / 360.0f)) & 0xFFFF;
	cmd->angles[1] = (int)((cl->viewangles.y + cl->cgameKickAngles.y) * (65536.0f / 360.0f)) & 0xFFFF;
	cmd->angles[2] = (int)((cl->viewangles.z + cl->cgameKickAngles.z) * (65536.0f / 360.0f)) & 0xFFFF;
	cmd->lastInput = (unsigned short)clientGameStates[localClientNum].lastInput;
	cmd->button_bits.array[0] |= cl->cgameExtraButton_bits.array[0];
	cmd->button_bits.array[1] |= cl->cgameExtraButton_bits.array[1];
	cl->cgameExtraButton_bits.array[0] = 0;
	cl->cgameExtraButton_bits.array[1] = 0;
}
#endif
