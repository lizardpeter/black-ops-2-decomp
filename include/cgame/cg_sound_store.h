// cgame/cg_sound.cpp, Store. Sound positions use the pose unless the entity is a brush model.
#pragma once
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"
#include "qcommon/qcommon.h"
#include "universal/q_shared.h"
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_pipeline_state_store.h"

extern "C" GfxWorld *store_world;
static_assert(__builtin_offsetof(GfxBrushModel, bounds) == 0x20, "GfxBrushModel.bounds");

#ifdef T6_STORE_SP
// Campaign has a different centity_t. CG_PlaySound 14015A6B0 reads the same three fields as MP.
struct centity_sp_t
{
	unsigned char unknown0[0x40];
	vec3_t poseOrigin;
	unsigned char unknown4C[0x184 - 0x4C];
	int solid;  // nextState.solid
	unsigned char unknown188[0x24C - 0x188];
	short index;  // nextState.index.brushmodel
	unsigned char unknown24E[0x398 - 0x24E];
};
static_assert(sizeof(centity_sp_t) == 0x398 && __builtin_offsetof(centity_sp_t, poseOrigin) == 0x40 &&
              __builtin_offsetof(centity_sp_t, solid) == 0x184 && __builtin_offsetof(centity_sp_t, index) == 0x24C,
              "centity_t (Campaign)");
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

struct SndPlayback;
void SND_PlayInternal(unsigned int id, int fadeTimeMs, float attenuation, SndEntHandle entHandle, const vec3_t *position,
                      const vec3_t *direction, bool notify, SndPlayback *playback, bool startPaused, bool setScriptValues,
                      float scriptPitch, float scriptPitchRate, float scriptAttenuation, float scriptAttenuationRate);
int SND_Playback(unsigned int alias, int fadeTimeMs, float attenuation, SndEntHandle entHandle, const vec3_t *position,
                 const vec3_t *direction, bool notify, bool startPaused);
#endif
