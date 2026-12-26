// game_mp/g_spawnsystem_mp.cpp (Store MP and Zombies)
#ifdef T6_STORE
#include "game_mp/g_spawnsystem_mp_store.h"
#include "game_mp/g_local_mp.h"
#include <math.h>
#include <string.h>
#include <xmmintrin.h>

extern "C" __m128 Store_SinCosPair(float yaw, float pitch);
extern "C" __m128 __libm_sse2_sincosf_(float angle);

// 00636ED0  game_mp/g_spawnsystem_mp.cpp:1400 (1402FD050).
// A point facing the objective gets the requested score. Other points lose their base weight.
void SpawnSystem_SetPointsBaseWeight(int teammask, vec3_t &objective_position, float angle, float score)
{
	constexpr float rad = 0.017453292f;
	if (!teammask)
		teammask = -1;
	float angle_cos = cosf(angle * rad);
	for (int i = 0; i < spawnSystem.spawnPointCount; ++i)
	{
		SpawnPoint &point = spawnSystem.spawnPoints[i];
		vec3_t forward;
		float values[4];
		if (point.entNum >= 0)
		{
			const vec3_t &angles = g_entities[point.entNum].currentAngles;
			_mm_storeu_ps(values, Store_SinCosPair(angles.y * rad, angles.x * rad));
			forward = {{values[1] * values[3], values[0] * values[3], -values[2]}};
		}
		else
		{
			_mm_storeu_ps(values, __libm_sse2_sincosf_(point.yaw * rad));
			forward = {{values[1], values[0], 0.0f}};
		}
		float x = objective_position.x - point.origin.x;
		float y = objective_position.y - point.origin.y;
		float z = objective_position.z - point.origin.z;
		float length = _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(y * y + x * x + z * z)));
		float scale = 1.0f / (length > 0.0f ? length : 1.0f);
		float dot = y * scale * forward.y + x * scale * forward.x + z * scale * forward.z;
		for (int team = 0; team < 9; ++team)
			if (teammask & (1 << team))
				point.baseWeight[team] = dot >= angle_cos ? score : 0.0f;
	}
}


// 1402FD490, called after GScr_RemoveInfluencer clears inUse.
void SpawnSystem_RemoveInfluencerFromList(SpawnInfluencer *influencer)
{
	if (spawnSystem.debugMode)
		return;

	auto &list = spawnSystem.sortedInfluencers;
	int &count = spawnSystem.sortedInfluencerCount;
	for (int i = 0; i < count; ++i)
	{
		if (list[i] != influencer)
			continue;
		if (i + 1 != count)
		{
			// B1420: the Store moves one extra slot. At capacity that reads the following two ints.
			auto *bytes = reinterpret_cast<unsigned char *>(&spawnSystem) + __builtin_offsetof(SpawnSystem_t, sortedInfluencers);
			memmove(&list[i], bytes + (i + 1) * sizeof(*list), (count - i) * sizeof(*list));
		}
		list[--count] = nullptr;
		return;
	}
}
#endif
