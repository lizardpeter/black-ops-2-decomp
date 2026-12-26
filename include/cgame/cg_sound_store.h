// cgame/cg_sound.cpp, Store. Sound positions use the pose unless the entity is a brush model.
#pragma once
#ifdef T6_STORE
#include "sound/snd_playback_store.h"
#include "qcommon/qcommon.h"
#include "universal/q_shared.h"
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_pipeline_state_store.h"

extern "C" GfxWorld *store_world;
static_assert(__builtin_offsetof(GfxBrushModel, bounds) == 0x20, "GfxBrushModel.bounds");

#ifdef T6_STORE_SP
#include "game_mp/g_local_mp.h"
struct cLinkInfo_s;
// Campaign has a different centity_t. CG_PlaySound 14015A6B0 reads the same three fields as MP.
struct centity_sp_t
{
	unsigned char unknown0[0x40];
	vec3_t poseOrigin;
	vec3_t poseAngles;
	unsigned char unknown58[0x178 - 0x58];
	int number;  // nextState.number
	unsigned char unknown17C[4];
	unsigned int loopSoundId;
	int solid;  // nextState.solid
	unsigned char unknown188[0x1C0 - 0x188];
	trajectory_t nextPos;  // nextState.lerp.pos
	unsigned char unknown1E4[0x22C - 0x1E4];
	short useCount;  // nextState.lerp.useCount
	unsigned char unknown22E[0x24C - 0x22E];
	short index;  // nextState.index.brushmodel
	unsigned char unknown24E[0x258 - 0x24E];
	short loopSoundFade;
	unsigned char unknown25A[0x278 - 0x25A];
	trajectory_t prevPos;  // prevState.pos
	unsigned char unknown29C[0x328 - 0x29C];
	cLinkInfo_s *linkInfo;
	unsigned char unknown330[0x38C - 0x330];
	unsigned int packed_bits[2];
	unsigned char unknown394[4];
};
static_assert(sizeof(centity_sp_t) == 0x398 && __builtin_offsetof(centity_sp_t, poseOrigin) == 0x40 &&
              __builtin_offsetof(centity_sp_t, solid) == 0x184 &&
              __builtin_offsetof(centity_sp_t, useCount) == 0x22C && __builtin_offsetof(centity_sp_t, index) == 0x24C,
              "centity_t (Campaign)");
static_assert(__builtin_offsetof(centity_sp_t, number) == 0x178 &&
              __builtin_offsetof(centity_sp_t, loopSoundId) == 0x180 &&
              __builtin_offsetof(centity_sp_t, loopSoundFade) == 0x258, "Campaign entity loop");
extern "C" centity_sp_t *cg_entitiesArray_sp[1];
#else
#include "cgame/cg_local.h"
static_assert(__builtin_offsetof(centity_t, nextState.solid) == 0x27C &&
              __builtin_offsetof(centity_t, nextState.index) == 0x2D0, "brush model (Store MP/ZM)");
#endif

SndEntHandle CG_SndEntHandle(LocalClientNum_t localClientNum, int entityNum);
void CG_PlaySound(LocalClientNum_t localClientNum, int entitynum, const vec3_t *origin, int fadeMs, bool doNotify,
                  float attenuation, unsigned int id);
int CG_PlaySoundWithHandle(LocalClientNum_t localClientNum, int entitynum, const vec3_t *origin, int fadeMs, bool doNotify,
                           float volume, unsigned int id);
#endif
