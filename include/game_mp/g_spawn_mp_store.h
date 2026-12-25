// game_mp/g_spawn_mp.cpp, Store build: the keys and values an entity in the map file is spawned with.
#pragma once
#ifdef T6_STORE
#include "universal/q_shared.h"

struct SpawnVar
{
	bool spawnVarsValid;  // false for one a script spawned
	int numSpawnVars;
	const char *spawnVars[64][2];  // key, value
	int numSpawnVarChars;
	char spawnVarChars[2048];
};
static_assert(sizeof(SpawnVar) == 0xC10 && __builtin_offsetof(SpawnVar, spawnVars) == 8, "SpawnVar");

extern "C" double atof(const char *string);
int G_SpawnInt(const SpawnVar *spawnVar, const char *key, const char *defaultString, int *out);

// 005E76A0  game/g_load_utils.cpp:190 (inlined): the key's value, `defaultString` and 0 without one
inline int G_SpawnString(const SpawnVar *spawnVar, const char *key, const char *defaultString, const char **out)
{
	for (int i = 0; i < spawnVar->numSpawnVars; ++i)
	{
		if (!I_stricmp(key, spawnVar->spawnVars[i][0]))
		{
			*out = spawnVar->spawnVars[i][1];
			return 1;
		}
	}
	*out = defaultString;
	return 0;
}
// 00633810  game_mp/g_spawn_mp.cpp:27 (inlined)
inline int G_SpawnFloat(const SpawnVar *spawnVar, const char *key, const char *defaultString, float *out)
{
	const char *string;
	const int present = G_SpawnString(spawnVar, key, defaultString, &string);
	*out = static_cast<float>(atof(string));
	return present;
}
#endif
