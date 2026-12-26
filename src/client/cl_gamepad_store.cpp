// client/cl_gamepad.cpp: reading a mapped axis and generating menu keys from stick movements.
#ifdef T6_STORE
#include <math.h>
#include "client/cl_gamepad_store.h"
#include "win32/win_gamepad.h"
#include "win32/win_shared.h"
#include "t6_static.h"

#define T6_SOURCE "win32/win_gamepad.cpp"
T6_STATIC GamePad s_gamePads[MAX_GPAD_COUNT] T6_AT("", "s_gamePads");
#undef T6_SOURCE
#define T6_SOURCE "client/cl_gamepad.cpp"
T6_STATIC GpadAxesGlob gaGlobs[MAX_LOCAL_CLIENTS] T6_AT("", "gaGlobs");
T6_STATIC const GamepadPhysicalAxis axisSameStick[GPAD_PHYSAXIS_COUNT] T6_AT("", "axisSameStick");

extern int store_140E61798;  // connection state, name made up
void CL_GamepadButtonEvent(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, int key, int down,
                           unsigned int time, int buttonEvent);

extern StickToCodeMap menuScrollAnalogList[2];

// 004FBCE0 (1401A2C30). Squared mapping scales each component by the length of the stick's two-axis vector.
// Keep the two squares in raw units until after each multiplication, as in the Store executable.
float CL_GamepadAxisValue(LocalClientNum_t localClientNum, int axis)
{
	const GpadAxesGlob &glob = gaGlobs[localClientNum];
	const GamepadVirtualAxisMapping &mapping = glob.virtualAxes[axis];
	if (mapping.physicalAxis == GPAD_PHYSAXIS_NONE)
		return 0.0f;
	const float raw = (float)glob.axesValues[mapping.physicalAxis];
	float value = raw * (1.0f / 65535.0f);
	if (mapping.mapType == GPAD_MAP_SQUARED)
	{
		const float scale = 1.0f / (65535.0f * 65535.0f);
		GamepadPhysicalAxis other = axisSameStick[mapping.physicalAxis];
		float paired = other == GPAD_PHYSAXIS_NONE ? 0.0f : (float)glob.axesValues[other];
		value *= sqrtf(raw * raw * scale + paired * paired * scale);
	}
	return value < -1.0f ? -1.0f : value > 1.0f ? 1.0f : value;
}

// 004FC6E0 (1401A29B0). When the stick crosses from one direction to the other the press precedes the release.
void CL_GamepadGenerateAPad(LocalClientNum_t localClientNum, ControllerIndex_t portIndex, int physicalAxis, int time)
{
	const GamePadStick stickForAxis[] = {GPAD_RX, GPAD_RY, GPAD_LX, GPAD_LY, GPAD_INVALID, GPAD_INVALID};
	GamePadStick stick = stickForAxis[physicalAxis];
	if (stick == GPAD_INVALID)
		return;
	const GamePad &pad = s_gamePads[portIndex];
	const int index = stick & ~0x40000000;
	for (int down = 1; down >= 0; --down)
	{
		for (int dir = 0; dir < 2; ++dir)
		{
			if (pad.stickDown[index][dir] == pad.stickDownLast[index][dir] || pad.stickDown[index][dir] != down)
				continue;
			for (const auto &mapping : menuScrollAnalogList)
				if (mapping.physicalAxis == physicalAxis)
				{
					CL_GamepadButtonEvent(localClientNum, portIndex, dir ? mapping.negCode : mapping.posCode, down, time, 0);
					break;
				}
			break;
		}
	}
}

// 004FC8A0 (1401A2B50). B0446: Store trusts the axis and client and keeps only the clock read on a change.
void CL_GamepadEvent(ControllerIndex_t portIndex, int physicalAxis, int value, int time)
{
	LocalClientNum_t client = Com_ControllerIndex_GetLocalClientNum(portIndex);
	int &previous = gaGlobs[client].axesValues[physicalAxis];
	if ((unsigned int)store_140E61798 < 4 && store_140E61798 != 2 && previous != value)
		Sys_Milliseconds();
	CL_GamepadGenerateAPad(client, portIndex, physicalAxis, time);
	previous = value;
}
#endif
