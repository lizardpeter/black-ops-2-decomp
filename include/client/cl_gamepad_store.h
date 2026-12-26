// client/cl_gamepad.cpp. The same 6 physical and 6 virtual axes as CoDMPServer_PC.
#pragma once
#include "qcommon/qcommon.h"

enum GamepadPhysicalAxis : int
{
	GPAD_PHYSAXIS_NONE = -1,
	GPAD_PHYSAXIS_RSTICK_X,
	GPAD_PHYSAXIS_RSTICK_Y,
	GPAD_PHYSAXIS_LSTICK_X,
	GPAD_PHYSAXIS_LSTICK_Y,
	GPAD_PHYSAXIS_RTRIGGER,
	GPAD_PHYSAXIS_LTRIGGER,
	GPAD_PHYSAXIS_COUNT
};

enum GamepadMapping : int
{
	GPAD_MAP_NONE = -1,
	GPAD_MAP_LINEAR,
	GPAD_MAP_SQUARED
};

struct GamepadVirtualAxisMapping
{
	GamepadPhysicalAxis physicalAxis;
	GamepadMapping mapType;
};

struct GpadAxesGlob
{
	int axesValues[GPAD_PHYSAXIS_COUNT];
	GamepadVirtualAxisMapping virtualAxes[6];
};
static_assert(sizeof(GpadAxesGlob) == 0x48 && __builtin_offsetof(GpadAxesGlob, virtualAxes) == 0x18, "GpadAxesGlob");

struct StickToCodeMap
{
	GamepadPhysicalAxis physicalAxis;
	int posCode;
	int negCode;
};
static_assert(sizeof(StickToCodeMap) == 12, "StickToCodeMap");

float CL_GamepadAxisValue(LocalClientNum_t localClientNum, int axis);
void CL_GamepadGenerateAPad(LocalClientNum_t localClientNum, ControllerIndex_t portIndex, int physicalAxis, int time);
void CL_GamepadEvent(ControllerIndex_t portIndex, int physicalAxis, int value, int time);
