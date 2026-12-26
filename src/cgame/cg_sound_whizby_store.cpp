// cgame/cg_sound.cpp, Store.
#ifdef T6_STORE
#include "cgame/cg_sound_spatial_store.h"
#include "sound/snd_whizby_store.h"
#include <math.h>

float CM_GetWaterHeight(const vec3_t &pos, float up, float down);

// 004B6C30:708 / 14015F030 / 1401621B0 / 14015AD30
void CG_SoundWhizby(LocalClientNum_t localClientNum, const WeaponDef *weapDef, const vec3_t &shotPosition,
                    const vec3_t &shotDirection, const vec3_t &position)
{
#ifdef T6_STORE_SP
	const vec3_t &center = reinterpret_cast<const cg_sp_t *>(cgArray)->vieworg;
#else
	static_assert(__builtin_offsetof(cg_t, refdef.vieworg) == 0x4D924, "Store listener origin");
	const vec3_t &center = cgArray->refdef.vieworg;
#endif
	const float x = shotPosition.x - center.x;
	const float y = shotPosition.y - center.y;
	const float z = shotPosition.z - center.z;
	const float length = sqrtf(y * y + x * x + z * z);
	const float scale = 1.0f / (length > 0.0f ? length : 1.0f);
	const float dot = y * scale * shotDirection.y + x * scale * shotDirection.x + z * scale * shotDirection.z;
	if (dot >= 0.0f)  // B0758: COMISS/JNC also lets an unordered dot product through.
		return;

	// B0759: Store still queries the water height, but leaves the dead isUnderwater argument unset.
	CM_GetWaterHeight(center, 200.0f, -200.0f);
	SND_Whizby(CG_SndEntHandle(localClientNum, ENTITYNUM_WORLD), shotPosition, shotDirection, position, center,
	           weapDef->whizbySound, false, weapDef->crackSound);
}
#endif
