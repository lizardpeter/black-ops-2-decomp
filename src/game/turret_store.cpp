// game/turret.cpp, Store build: turrets. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "game/turret.cpp"
#ifdef T6_STORE
#include "game_mp/g_spawn_mp_store.h"
#include "game_mp/g_local_mp.h"
#include "qcommon/qcommon.h"

void G_SpawnTurret(gentity_t *self, const char *weaponinfoname, SpawnVar *spawnVar);

// 00685FF0  game/turret.cpp:4097 (140349BD0)
void SP_turret(gentity_t *self, SpawnVar *spawnVar)
{
	const char *weaponinfoname;
	if (!G_SpawnString(spawnVar, "weaponinfo", "", &weaponinfoname))
		Com_Error(ERR_DROP, "\x15no weaponinfo specified for turret");
	G_SpawnTurret(self, weaponinfoname, spawnVar);
}
#endif
