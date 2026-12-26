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
// In Campaign the snapshot pointers are one slot later than in the MP cg_t (14015AB00).
struct cg_sp_t
{
	unsigned char unknown0[0x30];
	snapshot_s *snap;
	snapshot_s *nextSnap;
	unsigned char unknown40[0x9FAB4 - 0x40];
	vec3_t vieworg;  // refdef.vieworg in CG_SoundWhizby 14015AD30
};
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
