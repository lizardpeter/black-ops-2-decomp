// game_mp/g_scr_main_mp.cpp: zombie barrier collision and piece control.
#ifdef T6_STORE
#include "game_mp/g_zbarrier_mp_store.h"
#include "game_mp/g_dobj_store.h"
#include "game/g_script_args_store.h"

void ZBarrier_SetPieceState(gentity_t *ent, int piece, int state, float rate);
void G_DObjUpdate(gentity_t *ent);
int DObjGetContents(const DObj *obj);
void DObjCalcBounds(DObj *obj, vec3_t &mins, vec3_t &maxs);

// 0062CC80  g_scr_main_mp.cpp:19529 (1402F3E10)
void GScr_SetZBarrierPieceState(scr_entref_t entref)
{
	gentity_t *entity = BarrierEntity(entref);
	int piece = GScr_GetZBarrierPieceIndex(entity);
	unsigned short name = Scr_GetConstLowercaseString(SCRIPTINSTANCE_SERVER, 1);
	float rate = Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 3 ? Scr_GetFloat(SCRIPTINSTANCE_SERVER, 2) : 1.0f;
	int state;
	if (name == scr_const.open)
		state = 2;
	else if (name == scr_const.closed)
		state = 0;
	else if (name == scr_const.targetted_by_zombie)
		state = 4;
	else if (name == scr_const.opening)
		state = 1;
	else if (name == scr_const.closing)
		state = 3;
	else
	{
		Scr_ParamError(SCRIPTINSTANCE_SERVER, 1, "Unknown state for ZBarrier piece.");
		return;
	}
	ZBarrier_SetPieceState(entity, piece, state, rate);
}

// 0062CFD0  g_scr_main_mp.cpp:19649 (1402F41B0)
void GScr_SetZBarrierColModel(scr_entref_t entref)
{
	gentity_t *entity = BarrierEntity(entref);
	const char *name = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	entity->model = *name ? G_ModelIndex(name) : 0;
	G_DObjUpdate(entity);
	entity->r.svFlags |= 4;
	entity->contents = 0x2080;
	if (DObj *obj = Com_GetServerDObj(entity->s.number))
	{
		entity->contents |= DObjGetContents(obj);
		DObjCalcBounds(obj, entity->mins, entity->maxs);
	}
	SV_LinkEntity(entity);
}
#endif
