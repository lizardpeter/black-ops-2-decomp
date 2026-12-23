// cgame_mp/cg_local_mp.h: the multiplayer cgame's per-client state, as far as reconstructed code reads it.
#pragma once

#include "qcommon/qcommon.h"
#include "t6_assert.h"
#include "bgame/bg_public.h"
#include "universal/q_shared.h"

// Only the fields reconstructed code uses, at each build's offsets: the Store revision's cg_t is laid out
// differently past predictedPlayerState (its offsets from the Store code named beside the static_asserts).
#ifdef T6_STORE
// The scene the cgame renders this frame (0x170E0 bytes in the server PDB's x64 layout); only its fog bank.
struct refdef_t
{
	unsigned char unknown0[0x34];
	vec3_t vieworg;
	unsigned char unknown40[0x44 - 0x40];
	vec3_t viewaxis[3];
	unsigned char unknown68[0x16E22 - 0x68];
	unsigned short worldFogMode;
	unsigned char unknown16E24[0x170E0 - 0x16E24];
};
static_assert(sizeof(refdef_t) == 0x170E0, "refdef_t (x64)");
static_assert(__builtin_offsetof(refdef_t, worldFogMode) == 0x16E22, "refdef_t.worldFogMode (x64)");
#endif

// A snapshot from the server (0x24000 bytes on the server); only its head.
struct snapshot_s
{
	int snapFlags;
	int ping;
	int serverTime;
	int physicsTime;
	playerState_s ps;
};

struct cg_t
{
	unsigned char unknown0[0x8];
	int demoType;  // DemoType: 0 is DEMO_TYPE_NONE
	unsigned char unknownC[0x14 - 0xC];
	int renderScreen;  // the server PDB's; Demo_HiResScreenshotInternal 1405DF940 sets it around the capture
#ifdef T6_STORE
	unsigned char unknown18[0x28 - 0x18];
	snapshot_s *snap;
#else
	unsigned char unknown18[0x24 - 0x18];
#endif
	snapshot_s *nextSnap;
#ifdef T6_STORE
	unsigned char unknown38[0x48084 - 0x38];
	float frameInterpolation;
	int frametime;
#else
	unsigned char unknown28[0x4808C - 0x28];
#endif
	int time;
	int oldTime;
	unsigned char unknown48094[0x480A8 - 0x48094];
	playerState_s predictedPlayerState;
#ifdef T6_STORE
	int lastPlayerStateOverride;
	unsigned char unknown4AAB4[0x4AEC0 - 0x4AAB4];
	int predictedErrorTime;  // 0x4AEC0, CG_PredictPlayerState_Internal 140123A90
	vec3_t predictedError;
	unsigned char unknown4AED0[0x4D8F0 - 0x4AED0];
	refdef_t refdef;  // 0x4D8F0
	unsigned char unknown649D0[0x64B54 - 0x649D0];
	vec3_t damageKickAngles;
	unsigned char unknown64B60[0x6A53C - 0x64B60];
	int teamScores[10];  // 0x6A53C
	unsigned char unknown6A564[0x6B440 - 0x6A564];
	int bombTimer[2];  // 0x6B440, GetBombTime 1404489C0
	unsigned char unknown6B448[0x6B554 - 0x6B448];
	Weapon weaponSelect;
	int weaponSelectTime;  // CL_ParseGamestate's inlined CG_LoadMigrationPers (1401BAD74)
	bool weaponForcedSelect;
	unsigned char unknown6B55D[3];
	Weapon weaponLatestPrimary;  // 0x6B560
	unsigned char unknown6B564[0x6B664 - 0x6B564];  // lastWeaponForAlt ..
	int waterDropCount;  // 0x6B664
	int waterDropStartTime;
	int waterDropStopTime;
	unsigned char unknown6B670[0x6B69C - 0x6B670];  // weaponIdleTime ..
	vec3_t kickAVel;    // 0x6B69C, CG_KickAngles 14016B0A2: degrees a second
	vec3_t kickAngles;  // 0x6B6A8, 14016B189: the view's kick, part of the commands' angles
	unsigned char unknown6B6B4[0x6B7AC - 0x6B6B4];  // offsetAngles .. weaponLaserOff
	int holdBreathTime;  // 0x6B7AC
	int holdBreathInTime;
	int holdBreathDelay;
	float holdBreathFrac;
	unsigned char unknown6B7BC[0x83484 - 0x6B7BC];
	bool playerTeleported;  // 0x83484, CG_PredictPlayerState_Internal 140123A90 (the server PDB's fields, 0x2138 on)
	float flareRatioLastFrame;
	int stepViewStart;
	float stepViewChange;
	int lastFrame;
	int oldCommandTime;  // the last frame's predicted commandTime, origin and view angles
	vec3_t oldOrigin;
	vec3_t oldViewangles;
	unsigned char unknown834B4[0x882B4 - 0x834B4];
	int movers[64];  // 0x882B4: the entities the player may stand on, RestoreMovers 1406F522B
	int moversCount;
#else
	unsigned char unknown4AAB0[0x64A74 - 0x4AAB0];
	vec3_t damageKickAngles;
	int previousRecoilTime;
	float previousRecoilRatio;
	unsigned char unknown64A88[0x69674 - 0x64A88];
	Weapon weaponSelect;
	int weaponSelectTime;
	bool weaponForcedSelect;
	unsigned char unknown69680[0x87F00 - 0x69680];
#endif
};
#ifdef T6_STORE
// t6mp_msstore: CG_IsSprinting 140192650 (predicted pm_flags at 0x480B4); CL_KeyMove 140192D50 (weaponSelect)
static_assert(__builtin_offsetof(cg_t, predictedPlayerState) == 0x480A8, "cg_t.predictedPlayerState");
static_assert(__builtin_offsetof(cg_t, weaponSelect) == 0x6B554, "cg_t.weaponSelect");
static_assert(__builtin_offsetof(cg_t, renderScreen) == 0x14, "cg_t.renderScreen");
// CG_DrawDisconnect 1400DA680: nextSnap at 0x30 (its ps.commandTime at +0x10), time at 0x4808C
static_assert(__builtin_offsetof(cg_t, nextSnap) == 0x30, "cg_t.nextSnap");
static_assert(__builtin_offsetof(cg_t, time) == 0x4808C, "cg_t.time");
// CG_PredictPlayerState_Internal 140123A90
static_assert(__builtin_offsetof(cg_t, predictedErrorTime) == 0x4AEC0, "cg_t.predictedErrorTime");
static_assert(__builtin_offsetof(cg_t, playerTeleported) == 0x83484, "cg_t.playerTeleported");
static_assert(__builtin_offsetof(cg_t, oldCommandTime) == 0x83498, "cg_t.oldCommandTime");
static_assert(__builtin_offsetof(cg_t, oldViewangles) == 0x834A8, "cg_t.oldViewangles");
static_assert(__builtin_offsetof(cg_t, moversCount) == 0x883B4, "cg_t.moversCount");
static_assert(__builtin_offsetof(snapshot_s, ps) == 0x10, "snapshot_s.ps");
// CL_CreateCmd 140194E20 (CL_CopyDamageKickAngles inlined)
static_assert(__builtin_offsetof(cg_t, damageKickAngles) == 0x64B54, "cg_t.damageKickAngles");
// CL_ParseGamestate 1401BA390 (CG_LoadMigrationPers inlined)
static_assert(__builtin_offsetof(cg_t, weaponSelectTime) == 0x6B558, "cg_t.weaponSelectTime");
static_assert(__builtin_offsetof(cg_t, weaponForcedSelect) == 0x6B55C, "cg_t.weaponForcedSelect");
static_assert(__builtin_offsetof(cg_t, weaponLatestPrimary) == 0x6B560, "cg_t.weaponLatestPrimary");
static_assert(__builtin_offsetof(cg_t, holdBreathTime) == 0x6B7AC, "cg_t.holdBreathTime");
static_assert(__builtin_offsetof(cg_t, holdBreathInTime) == 0x6B7B0, "cg_t.holdBreathInTime");
static_assert(__builtin_offsetof(cg_t, holdBreathDelay) == 0x6B7B4, "cg_t.holdBreathDelay");
static_assert(__builtin_offsetof(cg_t, holdBreathFrac) == 0x6B7B8, "cg_t.holdBreathFrac");
// CG_DeployServerCommand 140155C50: the inlined CG_SetWorldFogActiveBank (refdef.worldFogMode at 0x64712),
// CG_SetTeamScore (teamScores at 0x6A53C) and CG_WaterDropsServerCommand (waterDropCount .. waterDropStopTime at
// 0x6B664): each the server PDB's x64 offset plus the 0x20 the Store's cg_t adds before refdef
static_assert(__builtin_offsetof(cg_t, refdef) + __builtin_offsetof(refdef_t, worldFogMode) == 0x64712,
              "cg_t.refdef.worldFogMode");
static_assert(__builtin_offsetof(cg_t, teamScores) == 0x6A53C, "cg_t.teamScores");
static_assert(__builtin_offsetof(cg_t, bombTimer) == 0x6B440, "cg_t.bombTimer");
static_assert(__builtin_offsetof(cg_t, waterDropCount) == 0x6B664, "cg_t.waterDropCount");
static_assert(__builtin_offsetof(cg_t, waterDropStopTime) == 0x6B66C, "cg_t.waterDropStopTime");
#else
static_assert(sizeof(cg_t) == 0x87F00, "cg_t");
static_assert(__builtin_offsetof(cg_t, predictedPlayerState) == 0x480A8, "cg_t.predictedPlayerState");
static_assert(__builtin_offsetof(cg_t, damageKickAngles) == 0x64A74, "cg_t.damageKickAngles");
static_assert(__builtin_offsetof(cg_t, nextSnap) == 0x24 && __builtin_offsetof(cg_t, time) == 0x4808C, "cg_t (server PDB)");
static_assert(__builtin_offsetof(cg_t, weaponSelect) == 0x69674, "cg_t.weaponSelect");
#endif

extern cg_t *cgArray;  // cg_main_mp.cpp: allocated when the cgame starts

// 00404400  cgame_mp/cg_local_mp.h:2150
// Null until the cgame starts. One local client: the index is always 0.
inline cg_t *CG_GetLocalClientGlobals(LocalClientNum_t localClientNum)
{
	if (!cgArray)
		return 0;
	assertf_in("c:\\t6\\code\\src\\cgame\\../cgame_mp/cg_local_mp.h", 2168, (localClientNum == 0),
	           "(localClientNum) = %i", localClientNum);
	return cgArray;
}

// cg_main_mp.cpp
const playerState_s *CG_GetPredictedPlayerState(LocalClientNum_t localClientNum);
