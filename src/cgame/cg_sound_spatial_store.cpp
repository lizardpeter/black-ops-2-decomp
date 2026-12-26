// cgame/cg_sound.cpp, Store. The sound thread uses both for a moving source.
#ifdef T6_STORE
#include "cgame/cg_sound_spatial_store.h"

#ifndef T6_STORE_SP
// 004B8620:534 / 14015ED50 / 140161ED0
bool CG_SoundEntInUse(SndEntHandle sndEnt)
{
	const int entIndex = sndEnt.handle & 0xFFF;
	// B0751: fake entity zero takes the same unconditional path as server entities.
	if (entIndex <= MAX_GENTITIES)
		return true;
	const auto localClientNum = static_cast<LocalClientNum_t>((sndEnt.handle >> 17) & 3);
	const centity_t *cent = CG_GetEntity(localClientNum, entIndex);
	return !(cent->packed_bits[1] & 1) && cg_fakeEntitiesInuseBitArray[localClientNum].testBit(entIndex - MAX_GENTITIES);
}

#endif

// The Store inlines these BG_EvaluateTrajectory cases (mask 0x4403) at both snapshot times.
static vec3_t SoundTrajectoryPosition(const trajectory_t &pos, int time)
{
	if (pos.trType == 0 || pos.trType == 1 || pos.trType == 10 || pos.trType == 14)
		return pos.trBase;
	vec3_t result;
	BG_EvaluateTrajectory(&pos, time, result);
	return result;
}

// 004B6800:549 / 14015EE00 / 140161F80 / 14015AB00
void CG_GetSoundEntityOrientation(SndEntHandle sndEnt, vec3_t *origin_out, vec3_t *const axis_out, vec3_t *velocity_out)
{
	const int entIndex = sndEnt.handle & 0xFFF;
	const auto localClientNum = static_cast<LocalClientNum_t>((sndEnt.handle >> 17) & 3);
#ifdef T6_STORE_SP
	const auto *cg = reinterpret_cast<const cg_sp_t *>(cgArray);
#else
	const cg_t *cg = cgArray;
#endif
	if (velocity_out)
	{
		if (!cg->snap || !cg->nextSnap)
			*velocity_out = {};
		else
		{
#ifdef T6_STORE_SP
			const centity_sp_t *entities = cg_entitiesArray_sp[localClientNum];
			const centity_sp_t *cent = &entities[entIndex];
			if (cent->linkInfo)
			{
				const centity_sp_t *parent = &entities[cent->linkInfo->linkEnt];
				if (parent && (parent->packed_bits[0] & 2))
					cent = parent;
			}
			const vec3_t current = SoundTrajectoryPosition(cent->prevPos, cg->snap->serverTime);
			const vec3_t next = SoundTrajectoryPosition(cent->nextPos, cg->nextSnap->serverTime);
#else
			centity_t *cent = CG_GetEntity(localClientNum, entIndex);
			if (CG_EntGetLinkToParent(localClientNum, cent))  // CG_EntityLinked (0041CB20) inlined
				cent = CG_GetEntity(localClientNum, cent->linkInfo->linkEnt);
			const vec3_t current = SoundTrajectoryPosition(cent->prevState.pos, cg->snap->serverTime);
			const vec3_t next = SoundTrajectoryPosition(cent->nextState.lerp.pos, cg->nextSnap->serverTime);
#endif
			// B0752: a displacement per snapshot, with no division by elapsed time.
			for (int i = 0; i < 3; ++i)
				(*velocity_out)[i] = next[i] - current[i];
		}
	}

	// CG_CopySoundEntityOrientation (004B6580) uses client zero's own pose even for a linked entity.
#ifdef T6_STORE_SP
	const centity_sp_t *cent = &cg_entitiesArray_sp[LOCAL_CLIENT_0][entIndex];
#else
	const centity_t *cent = CG_GetEntity(LOCAL_CLIENT_0, entIndex);
#endif
	*origin_out = cent->poseOrigin;
	AnglesToAxis(cent->poseAngles, axis_out);
}
#endif
