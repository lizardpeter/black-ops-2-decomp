// game/g_scr_mover.cpp, Store build: the entities scripts move, and commands that move them. Each comment gives the
// server's address and the Store MP's.
#define T6_SOURCE "game/g_scr_mover.cpp"
#ifdef T6_STORE
#include "game/g_scr_main_store.h"

struct DObj;
void G_DObjUpdate(gentity_t *ent);
int DObjGetContents(const DObj *obj);
void DObjCalcBounds(DObj *obj, vec3_t &mins, vec3_t &maxs);
void BG_EvaluateTrajectory(const trajectory_t *tr, int atTime, vec3_t &result);
extern "C" unsigned char objBuf[];  // DObj, 0x90 bytes each
extern short serverObjMap[MAX_GENTITIES];

enum
{
	TR_STATIONARY = 0,
	TR_INTERPOLATE = 1,
	SVF_4 = 4,
	SPAWNFLAG_SCRIPT_MOVER_1 = 1,
	HANDLER_SCRIPT_MOVER = 8,
	HANDLER_SCRIPT_MODEL = 9,
	FL_MOVER_SLIDE = static_cast<int>(0x80000000),
};

// 006C1FB0  qcommon/dobj_management.cpp (inlined)
static DObj *Com_GetServerDObj(int handle)
{
	return serverObjMap[handle] ? reinterpret_cast<DObj *>(&objBuf[0x90 * serverObjMap[handle]]) : nullptr;
}

// 00631E10  game/g_scr_mover.cpp:477 (inlined)
static void InitScriptMover(gentity_t *pSelf)
{
	pSelf->s.lerp.eFlags |= 0x10;
	pSelf->s.eType = ET_SCRIPTMOVER;
	pSelf->handler = HANDLER_SCRIPT_MOVER;
	pSelf->r.svFlags = 0;
	pSelf->s.lerp.pos.trBase = pSelf->currentOrigin;
	pSelf->s.lerp.pos.trType = TR_STATIONARY;
	pSelf->s.lerp.apos.trBase = pSelf->currentAngles;
	pSelf->s.lerp.apos.trType = TR_STATIONARY;
	pSelf->flags |= 0x1000;
}

// 00631E80  game/g_scr_mover.cpp:514 (1402F7690): the server also says why it goes
void SP_script_brushmodel(gentity_t *self, SpawnVar *)
{
	if (!SV_SetBrushModel(self))
	{
		G_FreeEntity(self);
		return;
	}
	InitScriptMover(self);
	SV_LinkEntity(self);
	if (self->spawnflags & SPAWNFLAG_SCRIPT_MOVER_1)
		self->flags |= 0x40000800;
}

// 00631F00  game/g_scr_mover.cpp:536 (1402F7740)
void SP_script_model(gentity_t *pSelf, SpawnVar *)
{
	G_DObjUpdate(pSelf);
	InitScriptMover(pSelf);
	pSelf->r.svFlags |= SVF_4;
	pSelf->contents = 0x2080;
	if (DObj *obj = Com_GetServerDObj(pSelf->s.number))
	{
		pSelf->contents |= DObjGetContents(obj);
		DObjCalcBounds(obj, pSelf->mins, pSelf->maxs);
	}
	SV_LinkEntity(pSelf);
	pSelf->handler = HANDLER_SCRIPT_MODEL;
	if (pSelf->spawnflags & SPAWNFLAG_SCRIPT_MOVER_1)
		pSelf->flags |= 0x40000800;
}

// name made up: what a mover's command is called on
static gentity_t *GetScriptMover(scr_entref_t entref)
{
	if (entref.classnum)
	{
		Scr_ObjectError(SCRIPTINSTANCE_SERVER, "not an entity");
		return nullptr;
	}
	gentity_t *ent = &g_entities[entref.entnum];
	if (ent->classname != scr_const.script_brushmodel && ent->classname != scr_const.script_model &&
	    ent->classname != scr_const.script_origin && ent->classname != scr_const.light)
		Scr_ObjectError(SCRIPTINSTANCE_SERVER,
		                va("entity %i is not a script_brushmodel, script_model, script_origin, or light", entref.entnum));
	return ent;
}
static bool IsFiniteVector(const vec3_t &v)
{
	return IsFinite(v.x) && IsFinite(v.y) && IsFinite(v.z);
}

// 00632200  game/g_scr_mover.cpp:702 (1402F7BD0), ScriptMover_GravityMove (00631C90) inlined
void ScriptEntCmd_GravityMove(scr_entref_t entref)
{
	gentity_t *mover = GetScriptMover(entref);
	vec3_t velocity;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, velocity);
	if (!IsFiniteVector(velocity))
		SCR_ERROR(va("invalid velocity parameter in movegravity command: %f %f %f", velocity.x, velocity.y, velocity.z));
	const float totalTime = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	mover->s.lerp.pos.trTime = level.time;
	mover->s.lerp.pos.trDuration = static_cast<int>(totalTime * 1000.0f);
	mover->s.lerp.pos.trBase = mover->currentOrigin;
	mover->s.lerp.pos.trDelta = velocity;
	mover->s.lerp.pos.trType = TR_GRAVITY;
	BG_EvaluateTrajectory(&mover->s.lerp.pos, level.time, mover->currentOrigin);
	SV_LinkEntity(mover);
}

// 00632390  game/g_scr_mover.cpp:730 (1402F7DB0)
void ScriptEntCmd_MoveSlide(scr_entref_t entref)
{
	gentity_t *mover = GetScriptMover(entref);
	vec3_t center;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, center);
	const float size = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	vec3_t velocity;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 2, velocity);
	if (!IsFiniteVector(velocity))
		SCR_ERROR(va("invalid velocity parameter in moveslide command: %f %f %f", velocity.x, velocity.y, velocity.z));
	mover->flags |= FL_MOVER_SLIDE;
	mover->slide.velocity = velocity;
	mover->slide.mins = {{center.x - size, center.y - size, center.z - size}};
	mover->slide.maxs = {{center.x + size, center.y + size, center.z + size}};
	mover->s.lerp.pos.trType = TR_INTERPOLATE;
}
#endif
