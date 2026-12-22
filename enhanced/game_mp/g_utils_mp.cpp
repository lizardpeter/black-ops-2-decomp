// enhanced/game_mp/g_utils_mp.cpp: G_Spawn lists the live entities before the "no free entities" error (P0089,
// records/bugs.tsv B0139). The faithful file is src/game_mp/g_utils_mp.cpp.
//
// At 1022 entities (ENTITYNUM_WORLD) the level ends with ERR_DROP "G_Spawn: no free entities" — the Zombies
// complaint on long Origins and Buried games, where map scripts keep entities alive. The dedicated server lists
// every entity first (G_PrintEntities) so the leak can be found, but the Store builds call Com_Error with nothing.
// The entity-number width can't be widened here (B0139 explains why), so this doesn't raise the cap; it restores a
// diagnostic. A full G_PrintEntities port needs gentity_s's classname/target/script fields and its string and model
// helpers, none mapped in the Store yet, so this prints a lighter tally: how many live entities there are of each
// entityState type (s.eType), which points at the leaking kind. It runs only on the already-fatal overflow path and
// reads only s.eType within the 0..num_entities slots, so it can't make a healthy game worse.
#define T6_SOURCE "game_mp/g_utils_mp.cpp"

#include "game_mp/g_local_mp.h"
#include "server/server.h"
#include "qcommon/qcommon.h"

#ifdef T6_STORE

// the live entities tallied by entityState type; eTypes at or past the bucket count fall in the last bucket
static void G_PrintEntityTypeCounts()
{
	const int NUM_BUCKETS = 48;
	int counts[NUM_BUCKETS] = {};
	for (int i = 0; i < level.num_entities; ++i)
	{
		int eType = level.gentities[i].s.eType;
		if (eType < 0)
			eType = NUM_BUCKETS - 1;
		else if (eType >= NUM_BUCKETS)
			eType = NUM_BUCKETS - 1;
		++counts[eType];
	}
	Com_Printf(26, "G_Spawn: %i entities in use, by entityState type:\n", level.num_entities);
	for (int eType = 0; eType < NUM_BUCKETS; ++eType)
	{
		if (counts[eType])
			Com_Printf(26, "%4i  type %i\n", counts[eType], eType);
	}
}

// 00643AA0  game_mp/g_utils_mp.cpp:1489 (Store MP 140309F60, ZM 14030A2D0; enhanced: the entity tally, B0139/P0089)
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
		G_PrintEntityTypeCounts();
		Com_Error(ERR_DROP, "\x15G_Spawn: no free entities");
	}
	e = &level.gentities[level.num_entities++];
	SV_LocateGameData(level.gentities, level.num_entities, sizeof(gentity_t), &level.clients->ps, sizeof(gclient_t),
	                  level.actors, sizeof(actor_t));
	G_InitGentity(e);
	return e;
}

#endif
