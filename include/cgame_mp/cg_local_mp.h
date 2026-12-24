// cgame_mp/cg_local_mp.h: the multiplayer cgame's per-client state, as far as reconstructed code reads it.
#pragma once

#include "qcommon/qcommon.h"
#include "t6_assert.h"
#include "bgame/bg_public.h"
#include "universal/q_shared.h"
#ifdef T6_STORE
#include "bgame/bg_animation_store.h"
#include "cgame/cg_local.h"
#endif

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
	unsigned char unknown68[0x280 - 0x68];
	float rimIntensity;
	vec4_t genericSceneVector[4];  // genericSceneVector0 .. genericSceneVector3
	unsigned char unknown2C4[0x16E22 - 0x2C4];
	unsigned short worldFogMode;
	unsigned char unknown16E24[0x170E0 - 0x16E24];
};
static_assert(sizeof(refdef_t) == 0x170E0, "refdef_t (x64)");
static_assert(__builtin_offsetof(refdef_t, worldFogMode) == 0x16E22, "refdef_t.worldFogMode (x64)");
static_assert(__builtin_offsetof(refdef_t, rimIntensity) == 0x280, "refdef_t.rimIntensity (x64)");
static_assert(__builtin_offsetof(refdef_t, genericSceneVector) == 0x284, "refdef_t.genericSceneVector0 (x64)");

struct Material;
// The views of the cameras a script places (cg_t's cameraData.scriptExtraCam)
struct ScriptExtraCam
{
	vec3_t origin[4];
	vec3_t angles[4];
	int entNum[4];
	float fov[4];
	int curCameraIndex;
	bool multiCamEnabled;
	bool multiCamRequest;
};
static_assert(sizeof(ScriptExtraCam) == 0x88, "ScriptExtraCam");
struct shellshock_parms_t;
struct shellshock_t
{
	const shellshock_parms_t *parms;
	int startTime;
	int duration;
	int loopEndTime;
	float sensitivity;
	vec2_t viewDelta;
	int hasSavedScreen;
	int visionSetStarted;
};
static_assert(sizeof(shellshock_t) == 0x28, "shellshock_t (Store)");
struct objectiveMapInfo_t
{
	Material *icon;
	float iconSize;
	unsigned char flags;  // a bit field in the server PDB: ignoreEntity, rotateWithEntity, flipMaterial, clipToMap, colorMaterialInCode, ..
};
static_assert(sizeof(objectiveMapInfo_t) == 0x10, "objectiveMapInfo_t (Store)");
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
	int clientNum;       // ClientNum_t
	int localClientNum;  // LocalClientNum_t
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
	centity_t predictedPlayerEntity;  // 0x4AAB8
	unsigned char unknown4AE90[0x4AEC0 - 0x4AE90];  // playerEntity
	int predictedErrorTime;  // 0x4AEC0, CG_PredictPlayerState_Internal 140123A90
	vec3_t predictedError;
	unsigned char unknown4AED0[0x4D8F0 - 0x4AED0];
	refdef_t refdef;  // 0x4D8F0
	vec3_t refdefViewAngles;  // 0x649D0
	unsigned char unknown649DC[0x64A7C - 0x649DC];  // cameraData
	ScriptExtraCam scriptExtraCam;                  // cameraData.scriptExtraCam
	unsigned char unknown64B04[0x64B54 - 0x64B04];
	vec3_t damageKickAngles;
	unsigned char unknown64B60[0x6A53C - 0x64B60];
	int teamScores[10];  // 0x6A53C
	unsigned char unknown6A564[0x6A640 - 0x6A564];
	objectiveMapInfo_t objectiveMapInfo[64][2];  // 0x6A640: the server's objectives, then the client scripts' 32
	objective_t clientObjectives[32];            // 0x6AE40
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
	unsigned char unknown6B6B4[0x6B778 - 0x6B6B4];  // offsetAngles .. vehicleControlsFadeTime
	shellshock_t shellshock;                        // 0x6B778
	unsigned char unknown6B7A0[0x6B7AC - 0x6B7A0];  // testShock, shellshockSoundActive
	int holdBreathTime;  // 0x6B7AC
	int holdBreathInTime;
	int holdBreathDelay;
	float holdBreathFrac;
	unsigned char unknown6B7BC[0x6B8B8 - 0x6B7BC];
	bgs_t bgs;  // 0x6B8B8, as far as it is known
	unsigned char unknownAfterBgs[0x83484 - 0x6B8B8 - sizeof(bgs_t)];
	bool playerTeleported;  // 0x83484, CG_PredictPlayerState_Internal 140123A90 (the server PDB's fields, 0x2138 on)
	float flareRatioLastFrame;
	int stepViewStart;
	float stepViewChange;
	int lastFrame;
	int oldCommandTime;  // the last frame's predicted commandTime, origin and view angles
	vec3_t oldOrigin;
	vec3_t oldViewangles;
	unsigned char unknown834B4[0x83A70 - 0x834B4];
	Material *genericMaterialMap[64];  // 0x83A70: what the scripts' filters and overlays draw with, by map_material
	bool genericFilterPassEnabled[8][4];
	Material *genericFilterPassMaterial[8][4];
	int genericFilterPassTarget[8][4];
	int genericFilterPassSampler0[8][4];
	int genericFilterPassSampler1[8][4];
	float genericFilterPassParam[8][4][16];
	int genericFilterPassQuads[8][4];
	int genericFilterBitFlag[8];
	bool genericOverlayEnabled[3];
	Material *genericOverlayMaterial[3];
	float genericOverlayParam[3][16];
	int genericOverlaySortIndex[3];
	unsigned char unknown8489C[0x84A48 - 0x8489C];  // genericOverlayParamADS ..
	int alliesFlagAway;                             // 0x84A48
	int axisFlagAway;
	unsigned char unknown84A50[0x88124 - 0x84A50];
	bool useAlternateAimAssistParams;  // 0x88124
	bool useFlashLight;
	unsigned char unknown88126[0x882B4 - 0x88126];
	int movers[64];  // 0x882B4: the entities the player may stand on, RestoreMovers 1406F522B
	int moversCount;
	unsigned char unknown883B8[0x8B480 - 0x883B8];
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
// the client scripts' commands (cg_scr_main_store.cpp, cg_scr_main_mp_store.cpp)
static_assert(sizeof(cg_t) == 0x8B480, "cg_t (Store)");  // CScr_GetVehicleHealth 14014AB60: cgArray's stride
static_assert(__builtin_offsetof(cg_t, predictedPlayerEntity) == 0x4AAB8, "cg_t.predictedPlayerEntity");
static_assert(__builtin_offsetof(cg_t, refdef.rimIntensity) == 0x4DB70, "cg_t.refdef.rimIntensity");  // 140149540
static_assert(__builtin_offsetof(cg_t, refdefViewAngles) == 0x649D0, "cg_t.refdefViewAngles");        // 140140000
static_assert(__builtin_offsetof(cg_t, scriptExtraCam.entNum) == 0x64ADC, "cg_t.cameraData.scriptExtraCam.entNum");  // 1401519B0
static_assert(__builtin_offsetof(cg_t, objectiveMapInfo[32][0].flags) == 0x6AA4C, "cg_t.objectiveMapInfo");           // 14014C670
static_assert(__builtin_offsetof(cg_t, clientObjectives[0].entNum) == 0x6AE50, "cg_t.clientObjectives");
static_assert(__builtin_offsetof(cg_t, shellshock.duration) == 0x6B784, "cg_t.shellshock");  // 1401503C0
static_assert(__builtin_offsetof(cg_t, bgs.time) == 0x6B8D8, "cg_t.bgs.time");               // 14013F1F0
static_assert(__builtin_offsetof(cg_t, bgs.clientinfo[0].attachedVehEntNum) == 0x6BF9C, "clientInfo_t.attachedVehEntNum");  // 140135450
static_assert(__builtin_offsetof(cg_t, genericFilterPassMaterial) == 0x83C90, "cg_t.genericFilterPassMaterial");  // 140143230
static_assert(__builtin_offsetof(cg_t, genericFilterPassParam) == 0x83F10, "cg_t.genericFilterPassParam");        // 140143580
static_assert(__builtin_offsetof(cg_t, genericFilterPassQuads) == 0x84710, "cg_t.genericFilterPassQuads");        // 140143470
static_assert(__builtin_offsetof(cg_t, genericFilterBitFlag) == 0x84790, "cg_t.genericFilterBitFlag");            // 1401436C0
static_assert(__builtin_offsetof(cg_t, genericOverlayEnabled) == 0x847B0, "cg_t.genericOverlayEnabled");          // 140143C00
static_assert(__builtin_offsetof(cg_t, genericOverlayParam) == 0x847D0, "cg_t.genericOverlayParam");              // 140143900
static_assert(__builtin_offsetof(cg_t, genericOverlaySortIndex) == 0x84890, "cg_t.genericOverlaySortIndex");      // 1401437E0
static_assert(__builtin_offsetof(cg_t, alliesFlagAway) == 0x84A48, "cg_t.alliesFlagAway");                        // 140150CB0
static_assert(__builtin_offsetof(cg_t, useAlternateAimAssistParams) == 0x88124, "cg_t.useAlternateAimAssistParams");  // 1401515A0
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
