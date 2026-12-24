// cgame/cg_weapons.cpp, Store builds: the hits on the riot shield the player holds up.
#ifdef T6_STORE

#include "cgame_mp/cg_local_mp.h"
#include "universal/dvar.h"

extern const dvar_t *bg_shieldHitEncodeWidthVM;
extern const dvar_t *bg_shieldHitEncodeHeightVM;

enum
{
	SHIELD_SEGCOUNT_Y = 16,
	SHIELD_SEGCOUNT_Z = 8,
};

// DecodeShieldSegmentToPos, inlined (the 360 client's name): the middle of one of a side's equal segments
static float DecodeShieldSegmentToPos(int segment, float low, float high, float segmentSize)
{
	return (high - low) * segmentSize * ((float)segment + 0.5f) + low;
}

// Name made up (14018C860): where a hit on the held shield is in the world. The hit is a byte: the side in bit 0, the
// height in the next three, the width in the rest (BG_ShieldHitDecode, inlined).
void CG_ViewmodelShieldHitPosition(LocalClientNum_t /*localClientNum*/, const cg_t *cgameGlob, unsigned int encoded,
                                   vec3_t *position, bool *hitFront)
{
	float width[2] = {0.0f, 0.0f}, height[2] = {0.0f, 0.0f};
	if (bg_shieldHitEncodeWidthVM)
	{
		width[0] = bg_shieldHitEncodeWidthVM->current.vector[0];
		width[1] = bg_shieldHitEncodeWidthVM->current.vector[1];
	}
	if (bg_shieldHitEncodeHeightVM)
	{
		height[0] = bg_shieldHitEncodeHeightVM->current.vector[0];
		height[1] = bg_shieldHitEncodeHeightVM->current.vector[1];
	}
	const float forward = encoded & 1 ? 1.0f : -1.0f;
	*hitFront = encoded & 1;
	const float left = DecodeShieldSegmentToPos(encoded >> 4 & (SHIELD_SEGCOUNT_Y - 1), width[0], width[1], 1.0f / SHIELD_SEGCOUNT_Y);
	const float up = DecodeShieldSegmentToPos(encoded >> 1 & (SHIELD_SEGCOUNT_Z - 1), height[0], height[1], 1.0f / SHIELD_SEGCOUNT_Z);
	const refdef_t &refdef = cgameGlob->refdef;
	for (int i = 0; i < 3; ++i)
	{
		(*position)[i] = left * refdef.viewaxis[1][i] + forward * refdef.viewaxis[0][i] + up * refdef.viewaxis[2][i];
		(*position)[i] += refdef.vieworg[i];
	}
}
#endif
