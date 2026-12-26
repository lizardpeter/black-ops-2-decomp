// game_mp/g_scr_main_mp.cpp, Store build: the objective array and its per-client visibility masks.
#ifdef T6_STORE
#include "game/g_script_args_store.h"

static int ObjectiveIndex()
{
	int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	if (index < 0 || index > 31)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0,
		               va("index %i is an illegal objective index. Valid indexes are 0 to %i\n", index, 31));
	}
	return index;
}

static void ClearObjectiveEntity(objective_t &objective)
{
	if (objective.entNum == ENTITYNUM_NONE)
		return;
	gentity_t &entity = g_entities[objective.entNum];
	if (entity.r.inuse)
		entity.r.svFlags &= ~0x10;
	objective.entNum = ENTITYNUM_NONE;
}

// 0061AC30  g_scr_main_mp.cpp:5351 (1402D7E40)
void Scr_Objective_Delete()
{
	int index = ObjectiveIndex();
	objective_t &objective = level.objectives[index];
	ClearObjectiveEntity(objective);
	objective.state = 0;
	objective.origin = {};
	objective.entNum = ENTITYNUM_NONE;
	objective.teamNum = 0;
	objective.icon = 0;
	objective.name = 0;
	level.objectivesClientMask[index][0] = 0;
	level.objectivesClientMask[index][1] = 0;
}

// 0061AE00  g_scr_main_mp.cpp:5403 (1402D81C0)
void Scr_Objective_Position()
{
	objective_t &objective = level.objectives[ObjectiveIndex()];
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, objective.origin);
	for (float &component : objective.origin.v)
		component = static_cast<float>(_mm_cvttss_si32(_mm_set_ss(component)));
}

// 0061AE90  g_scr_main_mp.cpp:5428 (1402D82A0)
void Scr_Objective_OnEntity()
{
	objective_t &objective = level.objectives[ObjectiveIndex()];
	ClearObjectiveEntity(objective);
	gentity_t *entity = Scr_GetEntity(1);
	entity->r.svFlags |= 0x10;
	objective.entNum = static_cast<short>(entity->s.number);
}

// 0061AF20  g_scr_main_mp.cpp:5455 (1402D83A0)
void Scr_Objective_ClearEntity()
{
	ClearObjectiveEntity(level.objectives[ObjectiveIndex()]);
}

// 0061AF90  g_scr_main_mp.cpp:5510 (1402D8440)
void Scr_Objective_SetVisibleToPlayer()
{
	int index = ObjectiveIndex();
	gentity_t *player = Scr_GetEntity(1);
	// Both commands report argument zero and use the visibility error text.
	if (!player->client)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "SetVisibleToPlayer called on non player entity\n");
		return;
	}
	int number = player->s.number;
	level.objectivesClientMask[index][number >> 5] &= ~(1u << (number & 31));
}

// 0061B010  g_scr_main_mp.cpp:5542 (1402D8550)
void Scr_Objective_SetInvisibleToPlayer()
{
	int index = ObjectiveIndex();
	gentity_t *player = Scr_GetEntity(1);
	int number = player->s.number;
	level.objectivesClientMask[index][number >> 5] |= 1u << (number & 31);
}

// 0061B0A0  g_scr_main_mp.cpp:5568 (1402D8620)
void Scr_Objective_SetVisibleToAll()
{
	int index = ObjectiveIndex();
	level.objectivesClientMask[index][0] = 0;
	level.objectivesClientMask[index][1] = 0;
}

// 0061B0F0  g_scr_main_mp.cpp:5589 (1402D8690)
void Scr_Objective_SetInvisibleToAll()
{
	int index = ObjectiveIndex();
	level.objectivesClientMask[index][0] = -1;
	level.objectivesClientMask[index][1] = -1;
}

// 0061B140  g_scr_main_mp.cpp:5611 (1402D8700)
void Scr_Objective_SetPlayerUsing()
{
	int index = ObjectiveIndex();
	gentity_t *player = Scr_GetEntity(1);
	// Both commands report argument zero and use the visibility error text.
	if (!player->client)
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 0, "SetVisibleToPlayer called on non player entity\n");
		return;
	}
	int number = player->s.number;
	level.objectives[index].clientUseMask[number >> 5] |= 1u << (number & 31);
}

// 0061B1C0  g_scr_main_mp.cpp:5646 (1402D8810)
void Scr_Objective_ClearPlayerUsing()
{
	int index = ObjectiveIndex();
	gentity_t *player = Scr_GetEntity(1);
	int number = player->s.number;
	level.objectives[index].clientUseMask[number >> 5] &= ~(1u << (number & 31));
}

// 0061B260  g_scr_main_mp.cpp:5675 (1402D88F0)
void Scr_Objective_ClearAllUsing()
{
	// B1003: the Store sets all the bits even though ClearPlayerUsing clears one.
	level.objectives[ObjectiveIndex()].clientUseMask[0] = -1;
}

// 0061B2B0  g_scr_main_mp.cpp:5702 (1402D8960)
void Scr_Objective_SetProgress()
{
	objective_t &objective = level.objectives[ObjectiveIndex()];
	float value = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1) * 255.0f;
	objective.progress = static_cast<unsigned char>(value >= 255.0f ? 255.0f : value > 0.0f ? value : 0.0f);
}

// 0062FBC0  g_scr_main_mp.cpp:5729 (1402D8A00)
void Scr_Objective_SetGamemodeFlags()
{
	objective_t &objective = level.objectives[ObjectiveIndex()];
	objective.gamemodeFlags = static_cast<unsigned char>(Scr_GetInt(SCRIPTINSTANCE_SERVER, 1));
}

// 0061B360  g_scr_main_mp.cpp:5752 (1402D8A70)
void Scr_Objective_GetGamemodeFlags()
{
	Scr_AddInt(SCRIPTINSTANCE_SERVER, level.objectives[ObjectiveIndex()].gamemodeFlags);
}

// 0062FC40  g_scr_main_mp.cpp:5852 (1402D8C90)
void GScr_Objective_Team()
{
	objective_t &objective = level.objectives[ObjectiveIndex()];
	objective.teamNum = static_cast<unsigned char>(Scr_GetTeam(SCRIPTINSTANCE_SERVER, 1));
}

// 0062FCC0  g_scr_main_mp.cpp:5876 (1402D8D00)
void GScr_Objective_VisibleTeams()
{
	objective_t &objective = level.objectives[ObjectiveIndex()];
	objective.teamMask = static_cast<short>(Scr_GetInt(SCRIPTINSTANCE_SERVER, 1));
}
#endif
