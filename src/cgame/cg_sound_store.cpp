// cgame/cg_sound.cpp, Store build: sounds of entities and places. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "cgame/cg_local.h"
#include "gfx_d3d/r_store_local.h"

union SndEntHandle
{
	unsigned int handle;
};
struct SndPlayback;
SndEntHandle CG_SndEntHandle(LocalClientNum_t localClientNum, int entityNum);
void SND_PlayInternal(unsigned int id, int fadeMs, float attenuation, SndEntHandle ent, const vec3_t *org0, const vec3_t *org1,
                      bool doNotify, SndPlayback *playback, bool unknown9, bool unknown10, float unknown11, float unknown12, float unknown13,
                      float unknown14);
int SND_PlaybackBundle(unsigned int id, int fadeMs, float attenuation, SndEntHandle ent, const vec3_t *org0, const vec3_t *org1, bool doNotify,
                       bool unknown7, float unknown8, float unknown9, float unknown10, float unknown11);

enum { SOLID_BMODEL = 0xFFFFFF };  // entityState_s.solid of a brush model

// name made up: where an entity sounds from: a brush model's middle, any other's origin
static const vec3_t *CG_GetSoundOrigin(LocalClientNum_t localClientNum, int entitynum, vec3_t *origin)
{
	const centity_t *cent = CG_GetEntity(localClientNum, entitynum);
	if (cent->nextState.solid == SOLID_BMODEL)
	{
		const GfxBrushModel *bmodel = &store_world->models[static_cast<int>(cent->nextState.index)];
		origin->x = (bmodel->bounds[1][0] + bmodel->bounds[0][0]) * 0.5f + cent->poseOrigin.x;
		origin->y = (bmodel->bounds[0][1] + bmodel->bounds[1][1]) * 0.5f + cent->poseOrigin.y;
		origin->z = (bmodel->bounds[0][2] + bmodel->bounds[1][2]) * 0.5f + cent->poseOrigin.z;
	}
	else
	{
		*origin = cent->poseOrigin;
	}
	return origin;
}

// 004B6170  cgame/cg_sound.cpp:404 (14015E870; of an alias by its id): -1 for none. The Store compiled
// SND_PlaybackBundle for what its callers have in common: no second place, no notify, and the four numbers.
int CG_PlaySoundWithHandle(LocalClientNum_t localClientNum, int entitynum, const vec3_t *origin, int fadeMs, bool doNotify, float attenuation,
                           unsigned int id)
{
	vec3_t entOrigin;
	if (!origin)
		origin = CG_GetSoundOrigin(localClientNum, entitynum, &entOrigin);
	if (!id)
		return -1;
	return SND_PlaybackBundle(id, fadeMs, attenuation, CG_SndEntHandle(localClientNum, entitynum), origin, nullptr, doNotify, false,
	                          1.0f, 0.25f, 1.0f, 0.1f);
}
// 004B5F80  cgame/cg_sound.cpp:350 (14015E6D0; of an entity, and of an alias by its id)
void CG_PlaySound(LocalClientNum_t localClientNum, int entitynum, const vec3_t *origin, int fadeMs, bool doNotify, float attenuation,
                  unsigned int id)
{
	vec3_t entOrigin;
	if (!origin)
		origin = CG_GetSoundOrigin(localClientNum, entitynum, &entOrigin);
	if (id)
		SND_PlayInternal(id, fadeMs, attenuation, CG_SndEntHandle(localClientNum, entitynum), origin, nullptr, doNotify, nullptr, false, false,
		                 1.0f, 0.25f, 1.0f, 0.1f);
}
#endif
