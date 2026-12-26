// The Store shellshock asset uses the server's 0x204-byte layout, including the unused snapshot slot.
#pragma once

enum ShockViewTypes
{
	SHELLSHOCK_VIEWTYPE_BLURRED = 0,
	SHELLSHOCK_VIEWTYPE_FLASHED = 1,
	SHELLSHOCK_VIEWTYPE_NONE = 2,
};

struct shellshock_parms_t
{
	struct
	{
		int blurredFadeTime;
		int blurredEffectTime;
		int flashWhiteFadeTime;
		int flashShotFadeTime;
		ShockViewTypes type;
	} screenBlend;
	struct
	{
		int fadeTime;
		float kickRate;
		float kickRadius;
	} view;
	struct
	{
		bool affect;
		char loop[64];
		char loopSilent[64];
		char end[64];
		char endAbort[64];
		int fadeInTime;
		int fadeOutTime;
		float drylevel;
		float wetlevel;
		char roomtype[64];
		int modEndDelay;
		int loopFadeTime;
		int loopEndDelay;
		char snapshot[64];
	} sound;
	struct
	{
		bool affect;
		int fadeTime;
		float mouseSensitivity;
		float maxPitchSpeed;
		float maxYawSpeed;
	} lookControl;
	struct
	{
		float scale;
	} movement;
	struct
	{
		bool affect;
	} animation;
	struct
	{
		char name[32];
		int inTime;
		int outTime;
	} visionSet;
};
static_assert(sizeof(shellshock_parms_t) == 0x204, "shellshock_parms_t");
static_assert(__builtin_offsetof(shellshock_parms_t, view) == 0x14, "shellshock_parms_t.view");
static_assert(__builtin_offsetof(shellshock_parms_t, sound) == 0x20, "shellshock_parms_t.sound");
static_assert(__builtin_offsetof(shellshock_parms_t, sound.snapshot) == 0x180, "shellshock_parms_t.sound.snapshot");
static_assert(__builtin_offsetof(shellshock_parms_t, lookControl) == 0x1C0, "shellshock_parms_t.lookControl");
static_assert(__builtin_offsetof(shellshock_parms_t, movement) == 0x1D4, "shellshock_parms_t.movement");
static_assert(__builtin_offsetof(shellshock_parms_t, animation) == 0x1D8, "shellshock_parms_t.animation");
static_assert(__builtin_offsetof(shellshock_parms_t, visionSet) == 0x1DC, "shellshock_parms_t.visionSet");

void BG_SetShellShockParmsFromDvars(shellshock_parms_t *parms);
int BG_GetMaxSprintTime(const struct playerState_s *ps);
int EncodeShieldPosToSegment(float pos, float minPos, float maxPos, int segments);
