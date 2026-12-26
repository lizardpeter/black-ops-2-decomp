// Entity state read by cgame/cg_sound.cpp in the Store builds.
#pragma once
#ifdef T6_STORE
#include "cgame/cg_sound_store.h"
#include "cgame_mp/cg_local_mp.h"
#include "qcommon/bitarray.h"
extern bitarray<768> cg_fakeEntitiesInuseBitArray[1];

struct cLinkInfo_s
{
	vec3_t axis[4];
	int linkEnt;
	int linkTag;
	vec3_t relativeAngles;
	unsigned int packed_bits;
};
static_assert(sizeof(cLinkInfo_s) == 0x48 && __builtin_offsetof(cLinkInfo_s, linkEnt) == 0x30, "cLinkInfo_s");
#ifdef T6_STORE_SP
struct snapshot_sp_t
{
	unsigned char unknown0[8];
	int serverTime;
	unsigned char unknownC[0x15C - 0xC];
	int clientNum;  // ps.clientNum
};
static_assert(__builtin_offsetof(snapshot_sp_t, serverTime) == 8 &&
              __builtin_offsetof(snapshot_sp_t, clientNum) == 0x15C, "Campaign snapshot");
struct clientInfo_sp_t
{
	int team;
	unsigned char unknown4[0x768 - 4];
};
static_assert(sizeof(clientInfo_sp_t) == 0x768, "Campaign client team stride");
// In Campaign the snapshot pointers are one slot later than in the MP cg_t (14015AB00).
struct cg_sp_t
{
	int clientNum;
	unsigned char unknown4[0x30 - 4];
	snapshot_sp_t *snap;
	snapshot_sp_t *nextSnap;
	unsigned char unknown40[0x9C38C - 0x40];
	int eFlags;  // predictedPlayerState
	unsigned char unknown9C390[0x9C418 - 0x9C390];
	float fWeaponPosFrac;
	unsigned char unknown9C41C[0x9FAB4 - 0x9C41C];
	vec3_t vieworg;  // refdef.vieworg in CG_SoundWhizby 14015AD30
	unsigned char unknown9FAC0[4];
	vec3_t viewaxis[3];
	unsigned char unknown9FAE8[0xD0AAC - 0x9FAE8];
	clientInfo_sp_t clientTeams[1];  // bgs.clientinfo[].team, from the first team field
};
static_assert(__builtin_offsetof(cg_sp_t, clientNum) == 0 && __builtin_offsetof(cg_sp_t, eFlags) == 0x9C38C &&
              __builtin_offsetof(cg_sp_t, fWeaponPosFrac) == 0x9C418 &&
              __builtin_offsetof(cg_sp_t, viewaxis) == 0x9FAC4 &&
              __builtin_offsetof(cg_sp_t, clientTeams[0].team) == 0xD0AAC, "Campaign listener state");
static_assert(__builtin_offsetof(cg_sp_t, vieworg) == 0x9FAB4, "Campaign sound listener");
static_assert(__builtin_offsetof(cg_sp_t, snap) == 0x30 && __builtin_offsetof(cg_sp_t, nextSnap) == 0x38,
              "Campaign snapshots");
static_assert(__builtin_offsetof(centity_sp_t, linkInfo) == 0x328 &&
              __builtin_offsetof(centity_sp_t, prevPos) == 0x278 &&
              __builtin_offsetof(centity_sp_t, nextPos) == 0x1C0 &&
              __builtin_offsetof(centity_sp_t, packed_bits) == 0x38C &&
              __builtin_offsetof(centity_sp_t, poseAngles) == 0x4C, "Campaign sound pose and trajectories");
#else
static_assert(__builtin_offsetof(centity_t, linkInfo) == 0x320 &&
              __builtin_offsetof(centity_t, prevState.pos) == 0x180 &&
              __builtin_offsetof(centity_t, nextState.lerp.pos) == 0x200 &&
              __builtin_offsetof(centity_t, poseAngles) == 0x4C, "sound entity pose and trajectories");
static_assert(__builtin_offsetof(cg_t, snap) == 0x28 && __builtin_offsetof(cg_t, nextSnap) == 0x30 &&
              __builtin_offsetof(snapshot_s, serverTime) == 8, "sound snapshot times");
centity_t *CG_EntGetLinkToParent(LocalClientNum_t localClientNum, centity_t *cent);
bool CG_SoundEntInUse(SndEntHandle sndEnt);
#endif
void BG_EvaluateTrajectory(const trajectory_t *tr, int atTime, vec3_t &result);
void AnglesToAxis(const vec3_t &angles, vec3_t *const axis);
void CG_GetSoundEntityOrientation(SndEntHandle sndEnt, vec3_t *origin_out, vec3_t *const axis_out, vec3_t *velocity_out);
#endif
