// Keep the trigonometry identical in both builds. Compare every point byte to detect writes
// outside the requested team slots and cover a point coincident with the objective.
#include "game_mp/g_spawnsystem_mp_store.h"
#include "game_mp/g_local_mp.h"
#include <cmath>
#include <cstring>
#include <xmmintrin.h>
#define MS __attribute__((ms_abi))

SpawnSystem_t spawnSystem;
gentity_t g_entities[MAX_GENTITIES];

extern "C" __m128 Store_SinCosPair(float yaw, float pitch)
{
	return _mm_setr_ps(sinf(yaw), cosf(yaw), sinf(pitch), cosf(pitch));
}
extern "C" __m128 __libm_sse2_sincosf_(float angle)
{
	return _mm_setr_ps(sinf(angle), cosf(angle), 0, 0);
}
extern "C" MS __m128 Pair(float yaw, float pitch) { return Store_SinCosPair(yaw, pitch); }
extern "C" MS __m128 Single(float angle) { return __libm_sse2_sincosf_(angle); }
extern "C" MS float Cos(float angle) { return cosf(angle); }

using SetWeight = void (MS *)(int, vec3_t &, float, float);
extern "C" int CheckWeights(SetWeight original, SpawnSystem_t *system, gentity_t *entities)
{
	unsigned random = 92389;
	auto next = [&]() { return random = random * 1664525u + 1013904223u; };
	auto value = [&]() { return static_cast<int>(next() % 7200) * 0.1f - 360.0f; };
	const float angles[] = {0, 45, 90, 135, 180, 360, -45, __builtin_nanf("")};
	for (int seed = 0; seed <= 200; ++seed)
	{
		spawnSystem.spawnPointCount = seed;
		vec3_t objective = {{value(), value(), value()}};
		for (int i = 0; i < 200; ++i)
		{
			SpawnPoint &point = spawnSystem.spawnPoints[i];
			point.entNum = i % 2 ? -1 : i;
			point.origin = i % 7 ? vec3_t{{value(), value(), value()}} : objective;
			point.yaw = value();
			g_entities[i].currentAngles = {{value(), value(), value()}};
			entities[i].currentAngles = g_entities[i].currentAngles;
			for (float &weight : point.baseWeight)
				weight = value();
		}
		int mask = seed % 3 ? next() : 0;
		float angle = angles[seed % 8];
		float score = value();
		memcpy(system, &spawnSystem, sizeof(spawnSystem));
		original(mask, objective, angle, score);
		SpawnSystem_SetPointsBaseWeight(mask, objective, angle, score);
		if (memcmp(system, &spawnSystem, sizeof(spawnSystem)))
			return seed + 1;
	}
	return 0;
}
