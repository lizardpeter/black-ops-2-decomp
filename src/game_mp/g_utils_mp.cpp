// game_mp/g_utils_mp.cpp: entity allocation.
#include "game_mp/g_local_mp.h"
#include "server/server.h"
#include "qcommon/qcommon.h"

// 00643AA0  game_mp/g_utils_mp.cpp:1489 (Store MP 140309F60, ZM 14030A2D0)
// A freed entity is reused once it has been free for 500 ms, or at once when the table is nearly full; otherwise
// the table grows. At 1022 entities (MAX_GENTITIES less the world and "none") the level ends with ERR_DROP: there is
// no larger table to grow into (bugs.tsv B0139). The Store build no longer lists the entities first.
gentity_t *G_Spawn()
{
	gentity_t *e = level.firstFreeEnt;
	if(e != nullptr && (level.time - e->eventTime >= 500 || level.num_entities >= ENTITYNUM_WORLD))
	{
		if(e->nextFree == nullptr)
			level.lastFreeEnt = nullptr;
		level.firstFreeEnt = e->nextFree;
		e->nextFree = nullptr;
		G_InitGentity(e);
		return e;
	}
	if(level.num_entities == ENTITYNUM_WORLD)
	{
#ifndef T6_STORE
		G_PrintEntities();
#endif
		Com_Error(ERR_DROP, "\x15G_Spawn: no free entities");
	}
	e = &level.gentities[level.num_entities++];
	SV_LocateGameData(level.gentities, level.num_entities, sizeof(gentity_t), &level.clients->ps, sizeof(gclient_t),
	                  level.actors, sizeof(actor_t));
	G_InitGentity(e);
	return e;
}
