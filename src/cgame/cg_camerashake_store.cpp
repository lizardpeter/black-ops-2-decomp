// cgame/cg_camerashake.cpp, Store build: explosions and script earthquakes shaking the view. Each comment gives the server's
// address and line and the Store MP's address.
#ifdef T6_STORE
#include <math.h>
#include <stdlib.h>

#include "cgame_mp/cg_local_mp.h"

bool Demo_IsTimeStopped();

struct CameraShake
{
	int time;
	float scale;
	float length;
	float radius;  // 0 for one that is the same everywhere
	vec3_t src;
	float size;         // what is left of it here, now
	float rumbleScale;  // and at its source
};
struct CameraShakeSet
{
	CameraShake shakes[4];
	float phase;
};
static_assert(sizeof(CameraShakeSet) == 0x94, "CameraShakeSet");
extern CameraShakeSet s_cameraShakeSet[1];

// 00425620  cgame/cg_camerashake.cpp:37 (1400C72B0): 0 once it is over. Outside its radius the size is negative, and divided
// by the strength instead of multiplied with it.
int CG_UpdateCameraShake(const cg_t *cgameGlob, CameraShake *shake)
{
	if (Demo_IsTimeStopped())
		return 0;
	const int elapsed = cgameGlob->time - shake->time;
	if (elapsed < 0)
		return 0;
	const float passed = static_cast<float>(elapsed);
	if (passed >= shake->length)
		return 0;
	float nearness = 1.0f;
	if (shake->radius > 0.0f)
	{
		const float x = cgameGlob->refdef.vieworg.x - shake->src.x;
		const float y = cgameGlob->refdef.vieworg.y - shake->src.y;
		const float z = cgameGlob->refdef.vieworg.z - shake->src.z;
		nearness = 1.0f - sqrtf(y * y + x * x + z * z) * (1.0f / shake->radius);
	}
	const float strength = (1.0f - passed / shake->length) * shake->scale;
	if (!(strength > 0.0f))
		return 0;
	shake->rumbleScale = strength;
	shake->size = nearness >= 0.0f ? nearness * strength : nearness / strength;
	return 1;
}

// 004258C0  cgame/cg_camerashake.cpp:89 (1400C73D0): in the place of one that is over, else of the smallest smaller one
void CG_StartShakeCamera(LocalClientNum_t localClientNum, float p, int duration, const vec3_t &src, float radius)
{
	const cg_t *cgameGlob = cgArray;
	CameraShake shake;
	shake.time = cgameGlob->time;
	shake.scale = p;
	shake.length = static_cast<float>(duration);
	shake.radius = radius;
	shake.src = src;
	shake.size = 0.0f;
	shake.rumbleScale = 0.0f;
	CG_UpdateCameraShake(cgameGlob, &shake);

	CameraShakeSet &set = s_cameraShakeSet[localClientNum];
	int i;
	for (i = 0; i < 4; ++i)
	{
		const CameraShake &old = set.shakes[i];
		if (old.time > cgameGlob->time || old.length + static_cast<float>(old.time) <= static_cast<float>(cgameGlob->time))
			break;
	}
	if (i == 4)
	{
		float smallest = shake.size;
		for (int j = 0; j < 4; ++j)
		{
			if (smallest > set.shakes[j].size)
			{
				smallest = set.shakes[j].size;
				i = j;
			}
		}
		if (i == 4)
			return;
	}
	set.shakes[i] = shake;
}

// 00425B20  cgame/cg_camerashake.cpp:147 (1400C7540): the largest, or the vehicle's rumble. Its phase is drawn anew while
// nothing shakes.
void CG_ShakeCamera(LocalClientNum_t localClientNum)
{
	cg_t *cgameGlob = cgArray;
	CameraShakeSet &set = s_cameraShakeSet[localClientNum];
	float size = 0.0f;
	float scale = 0.0f;
	const float time = static_cast<float>(cgameGlob->time);
	for (CameraShake &shake : set.shakes)
	{
		if (CG_UpdateCameraShake(cgameGlob, &shake) && shake.size > size)
		{
			scale = shake.rumbleScale;
			size = shake.size;
		}
	}
	const float rumble = cgameGlob->rumbleScale;
	if (rumble > size)
	{
		size = rumble;
		scale = rumble;
	}
	if (!(size > 0.0f))
	{
		set.phase = static_cast<float>(rand()) * 0.0001917476f - 3.1415927f;  // from minus to plus half a turn
		return;
	}
	if (size > 1.0f)
		size = 1.0f;
	cgameGlob->refdefViewAngles.x += sinf(time * 0.041887905f + set.phase) * scale * 18.0f * size;
	cgameGlob->refdefViewAngles.y += sinf(time * 0.07853982f + set.phase) * scale * 16.0f * size;
	cgameGlob->refdefViewAngles.z += sinf(time * 0.06283186f + set.phase) * scale * 10.0f * size;
}
#endif
