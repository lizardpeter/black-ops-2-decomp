// cgame/cg_sound.cpp, Store. Addresses below are the server PDB, MP, Zombies and Campaign.
#ifdef T6_STORE
#include "cgame/cg_sound_store.h"

// Inlined in both callers, even before testing the alias id. A brush's bounds are relative to its pose.
static vec3_t CG_SoundOrigin(LocalClientNum_t localClientNum, int entitynum)
{
#ifdef T6_STORE_SP
	const centity_sp_t *cent = &cg_entitiesArray_sp[localClientNum][entitynum];
	const auto &state = *cent;
#else
	const centity_t *cent = CG_GetEntity(localClientNum, entitynum);
	const auto &state = cent->nextState;
#endif
	if (state.solid != 0xFFFFFF)
		return cent->poseOrigin;

	const auto &bounds = store_world->models[static_cast<unsigned int>(state.index)].bounds;
	vec3_t origin;
	origin.x = (bounds[1][0] + bounds[0][0]) * 0.5f + cent->poseOrigin.x;
	origin.y = (bounds[0][1] + bounds[1][1]) * 0.5f + cent->poseOrigin.y;
	origin.z = (bounds[0][2] + bounds[1][2]) * 0.5f + cent->poseOrigin.z;
	return origin;
}

// 004B5DB0:297 / 14015E6D0 / 140161850 / 14015A6B0. SND_Play (008C0C10) is inlined.
void CG_PlaySound(LocalClientNum_t localClientNum, int entitynum, const vec3_t *origin, int fadeMs, bool doNotify,
                  float attenuation, unsigned int id)
{
	vec3_t tmpOrigin;
	if (!origin)
	{
		tmpOrigin = CG_SoundOrigin(localClientNum, entitynum);
		origin = &tmpOrigin;
	}
	if (id)
		SND_PlayInternal(id, fadeMs, attenuation, CG_SndEntHandle(localClientNum, entitynum), origin, nullptr, doNotify,
		                 nullptr, false, false, 1.0f, 0.25f, 1.0f, 0.1f);
}

// 004B5FC0:361 / 14015E870 / 1401619F0 / 14015A820
int CG_PlaySoundWithHandle(LocalClientNum_t localClientNum, int entitynum, const vec3_t *origin, int fadeMs, bool doNotify,
                           float volume, unsigned int id)
{
	vec3_t tmpOrigin;
	if (!origin)
	{
		tmpOrigin = CG_SoundOrigin(localClientNum, entitynum);
		origin = &tmpOrigin;
	}
	if (!id)
		return -1;
	// B0750: Store SND_Playback ignores direction and notify. Its callers only set position and startPaused.
	return SND_Playback(id, fadeMs, volume, CG_SndEntHandle(localClientNum, entitynum), origin, nullptr, doNotify, false);
}
#endif
