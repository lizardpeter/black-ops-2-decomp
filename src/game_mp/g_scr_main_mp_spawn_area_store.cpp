// game_mp/g_scr_main_mp.cpp: spawn points and telefrag checks.
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "game_mp/g_spawn_area_store.h"
#include "game_mp/g_spawnsystem_mp_store.h"
#include <string.h>

// 0061BB00  game_mp/g_scr_main_mp.cpp:6214 (1402D9660)
void _Scr_BoundsWouldTelefrag(vec3_t &mins, vec3_t &maxs)
{
	int touch[MAX_GENTITIES];
	areaParms_t area = {&mins, &maxs, touch, 0, MAX_GENTITIES, 0x2800000};
	CM_AreaEntities_r(1, &area);
	for (int i = 0; i < area.count; ++i)
	{
		const gentity_t &entity = g_entities[touch[i]];
		if ((entity.client && entity.client->ps.pm_type < 10) || entity.s.eType == ET_VEHICLE)
		{
			Scr_AddBool(SCRIPTINSTANCE_SERVER, true);
			return;
		}
	}
	Scr_AddBool(SCRIPTINSTANCE_SERVER, false);
}

// 0061BBA0  g_scr_main_mp.cpp:6252 (1402D9790)
void GScr_positionWouldTelefrag()
{
	vec3_t point;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, point);
	vec3_t mins = {{point.x - 15.0f, point.y - 15.0f, point.z}};
	vec3_t maxs = {{point.x + 15.0f, point.y + 15.0f, point.z + 70.0f}};
	_Scr_BoundsWouldTelefrag(mins, maxs);
}

// 0061BC50  g_scr_main_mp.cpp:6277 (1402D9820)
void GScr_BoundsWouldTelefrag()
{
	vec3_t mins, maxs;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, mins);
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, maxs);
	_Scr_BoundsWouldTelefrag(mins, maxs);
}

// 0061BCA0  g_scr_main_mp.cpp:6299 (1402D9860)
void GScr_RecordUsedSpawnPoint()
{
	// The server calls an empty function (008B3F40). The Store keeps just the argument reads.
	Scr_GetEntity(0);
	Scr_GetTeam(SCRIPTINSTANCE_SERVER, 1);
	vec3_t point;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 2, point);
}

// 00627D40  g_scr_main_mp.cpp:15386 (1402ECF70)
void GScr_ClearSpawnPoints()
{
	// SpawnSystem_ClearPoints (00636BD0), inlined.
	spawnSystem.spawnPointCount = 0;
	memset(spawnSystem.spawnPoints, 0, sizeof(spawnSystem.spawnPoints));
	spawnSystem.spawnPointIdShift = static_cast<int>(static_cast<unsigned>(spawnSystem.spawnPointIdShift) + 1000);
	spawnSystem.spawnPointsArchived = false;
}

// 00627D80  g_scr_main_mp.cpp:15420 (1402ECFC0)
void GScr_ClearSpawnPointsBaseWeight()
{
	// SpawnSystem_ClearPointsBaseWeight (00636E50), inlined.
	int teammask = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (!teammask)
		teammask = -1;
	for (int i = 0; i < spawnSystem.spawnPointCount; ++i)
	{
		for (int team = 0; team < 9; ++team)
			if (teammask & (1 << team))
				spawnSystem.spawnPoints[i].baseWeight[team] = 0.0f;
	}
}

// 00627DA0  g_scr_main_mp.cpp:15440 (1402ED0C0)
void GScr_SetSpawnPointsBaseWeight()
{
	int teammask = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	vec3_t position;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, position);
	float angle = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2);
	float score = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 3);
	SpawnSystem_SetPointsBaseWeight(teammask, position, angle, score);
}
#endif
