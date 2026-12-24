// game_mp/g_spawn_mp.cpp, Store build: what an entity in the map file is spawned with. Each comment gives the server's
// address and the Store MP's.
#define T6_SOURCE "game_mp/g_spawn_mp.cpp"
#ifdef T6_STORE
#include "game_mp/g_spawn_mp_store.h"

#include <stdlib.h>

// 00633850  game_mp/g_spawn_mp.cpp:38 (1402F8E40): the default is always "0", which the Store compiled in
int G_SpawnInt(const SpawnVar *spawnVar, const char *key, const char *, int *out)
{
	const char *string;
	const int present = G_SpawnString(spawnVar, key, "0", &string);
	*out = atoi(string);
	return present;
}
#endif
