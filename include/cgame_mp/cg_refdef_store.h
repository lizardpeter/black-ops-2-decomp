// The Store's refdef_t is shared by cg_t and the theater's saved camera view.
#pragma once

#include "universal/q_shared.h"

// An effect over the whole screen: the server PDB's GfxCompositeFx (named otherwise here, since
// gfx_d3d/r_pipeline_state_store.h defines it for the renderer)
struct ScreenFx
{
	vec2_t distortionScale;
	float blurRadius;
	float distortionMagnitude;
	float frameRate;
	int lastUpdate;
	int frame;
	int startMSec;
	int currentTime;
	int duration;
	bool enabled;
	bool scriptEnabled;
};
static_assert(sizeof(ScreenFx) == 0x2C, "GfxCompositeFx");

// The scene the cgame renders this frame (0x170E0 bytes in the server PDB's x64 layout).
struct refdef_t
{
	unsigned char unknown0[0x34];
	vec3_t vieworg;
	unsigned char unknown40[0x44 - 0x40];
	vec3_t viewaxis[3];
	unsigned char unknown68[0x258 - 0x68];
	float blurRadius;
	unsigned char unknown25C[0x280 - 0x25C];
	float rimIntensity;
	vec4_t genericSceneVector[4];  // genericSceneVector0 .. genericSceneVector3
	unsigned char unknown2C4[0x2F0 - 0x2C4];
	ScreenFx flameFx;
	ScreenFx waterSheetingFx;
	unsigned char unknown348[0xE88 - 0x348];
	struct
	{
		float curAmountTarget;
		float curAmount;
	} poisonFx;  // GfxPoison
	ScreenFx electrifiedFx;
	unsigned char unknownEBC[0x16E22 - 0xEBC];
	unsigned short worldFogMode;
	unsigned char unknown16E24[0x16E3C - 0x16E24];
	bool worldFogSnapTransition;
	bool worldFogUseSystemTime;
	unsigned char unknown16E3E[0x16F08 - 0x16E3E];
	unsigned short lutBankMask;
	short lutScriptIndex;
	unsigned char unknown16F0C[0x170D8 - 0x16F0C];
	bool darkness;  // name made up: the client scripts' enabledarkness (14014E2B0)
	unsigned char unknown170D9[0x170E0 - 0x170D9];
};
static_assert(sizeof(refdef_t) == 0x170E0, "refdef_t (x64)");
static_assert(__builtin_offsetof(refdef_t, worldFogMode) == 0x16E22, "refdef_t.worldFogMode (x64)");
static_assert(__builtin_offsetof(refdef_t, flameFx) == 0x2F0 && __builtin_offsetof(refdef_t, electrifiedFx) == 0xE90, "refdef_t.flameFx");
static_assert(__builtin_offsetof(refdef_t, rimIntensity) == 0x280, "refdef_t.rimIntensity (x64)");
static_assert(__builtin_offsetof(refdef_t, genericSceneVector) == 0x284, "refdef_t.genericSceneVector0 (x64)");
static_assert(__builtin_offsetof(refdef_t, lutBankMask) == 0x16F08 && __builtin_offsetof(refdef_t, darkness) == 0x170D8, "refdef_t.lutBankMask (x64)");
