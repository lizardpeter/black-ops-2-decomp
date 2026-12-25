// client/cl_gamepad.cpp (CoDMPServer_PC: cl_gamepad.obj), the Store build's functions.
#ifdef T6_STORE
#define T6_SOURCE "client/cl_gamepad.cpp"

#include <math.h>

#include "client/client.h"
#include "t6_static.h"

enum GamepadPhysicalAxis
{
	GPAD_PHYSAXIS_NONE = -1,
	GPAD_PHYSAXIS_COUNT = 6,
};

enum GamepadMapping
{
	GPAD_MAP_LINEAR = 0,
	GPAD_MAP_SQUARED = 1,
	GPAD_MAP_NONE = -1,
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
static_assert(sizeof(GpadAxesGlob) == 0x48, "GpadAxesGlob");

T6_STATIC GpadAxesGlob gaGlobs[1] T6_AT("", "gaGlobs");
extern const GamepadPhysicalAxis axisSameStick[GPAD_PHYSAXIS_COUNT];

// 004FBCE0  client/cl_gamepad.cpp:757 (1401A2C30)
// An axis's deflection, -1 to 1. A squared one is scaled by its whole stick's.
float CL_GamepadAxisValue(LocalClientNum_t localClientNum, int virtualAxis)
{
	const GpadAxesGlob &globs = gaGlobs[localClientNum];
	const GamepadVirtualAxisMapping &mapping = globs.virtualAxes[virtualAxis];
	float axisDeflection = 0.0f;
	if (mapping.physicalAxis != GPAD_PHYSAXIS_NONE)
	{
		const float value = (float)globs.axesValues[mapping.physicalAxis];
		axisDeflection = value * (1.0f / 65535.0f);
		if (mapping.mapType == GPAD_MAP_SQUARED)
		{
			// the compiler squared the values first and then scaled the squares
			const float scale = 1.0f / 65535.0f * (1.0f / 65535.0f);
			float other = 0.0f;
			const GamepadPhysicalAxis otherAxis = axisSameStick[mapping.physicalAxis];
			if (otherAxis != GPAD_PHYSAXIS_NONE)
			{
				other = (float)globs.axesValues[otherAxis];
				other = other * other * scale;
			}
			axisDeflection *= sqrtf(value * value * scale + other);
		}
	}
	if (axisDeflection > 1.0f)
		axisDeflection = 1.0f;
	if (axisDeflection < -1.0f)
		axisDeflection = -1.0f;
	return axisDeflection;
}
#endif
