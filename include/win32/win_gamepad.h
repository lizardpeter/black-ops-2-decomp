// win32/win_gamepad.cpp
#pragma once

#include "qcommon/qcommon.h"

#define MAX_GPAD_COUNT 1

enum GamePadStick
{
	GPAD_INVALID = 0,
	GPAD_LX = 0x40000000,
	GPAD_LY = 0x40000001,
	GPAD_RX = 0x40000002,
	GPAD_RY = 0x40000003,
};

// XInput's rumble (XINPUT_VIBRATION)
struct GamePadFeedback
{
	unsigned short wLeftMotorSpeed;
	unsigned short wRightMotorSpeed;
};

// One controller's state (0x7C bytes in both builds); only the fields reconstructed code reads.
struct GamePad
{
	bool enabled;
	unsigned char unknown1[8 - 1];
	float analogs[2];
	float lastAnalogs[2];
	float sticks[4];
	float lastSticks[4];
	bool stickDown[4][2];
	bool stickDownLast[4][2];
	unsigned char unknown48[0x50 - 0x48];
	GamePadFeedback feedback;
	unsigned char unknown54[0x7C - 0x54];
};
static_assert(__builtin_offsetof(GamePad, analogs) == 8 && __builtin_offsetof(GamePad, sticks) == 0x18,
              "GamePad analog inputs");
static_assert(__builtin_offsetof(GamePad, stickDown) == 0x38 && __builtin_offsetof(GamePad, stickDownLast) == 0x40,
              "GamePad stick edges");
static_assert(sizeof(GamePad) == 0x7C, "GamePad");
static_assert(__builtin_offsetof(GamePad, feedback) == 0x50, "GamePad");

bool GPad_IsActive(ControllerIndex_t portIndex);
void GPad_StopRumbles(ControllerIndex_t portIndex);
bool GPad_InUse(LocalClientNum_t localClientNum);
