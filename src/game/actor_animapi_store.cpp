// game/actor_animapi.cpp, Store build: which animation script an actor runs. Each comment gives the server's address and the
// Store MP's.
#define T6_SOURCE "game/actor_animapi.cpp"
#ifdef T6_STORE
#include "game/actor_local_store.h"
#include "clientscript/cscr_internal_store.h"

// 0086B490  game/actor_animapi.cpp:55 (14052DD80)
void Actor_KillAnimScript(actor_t *actor)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(actor);
	if (self->pAnimScriptFunc)
	{
		self->pPrevAnimScriptFunc = self->pAnimScriptFunc;
		self->prevAnimScriptTerminated = false;
	}
	self->pAnimScriptFunc = nullptr;
	if (self->AnimScriptHandle)
	{
		Scr_Notify(self->ent, scr_const.killanimscript, 0);
		Scr_FreeThread(SCRIPTINSTANCE_SERVER, self->AnimScriptHandle);
		self->AnimScriptHandle = 0;
		self->animscriptOverrideRunTo = 0;
	}
}

// 0086B750  game/actor_animapi.cpp:193 (14052E120): out of another's way, once it moves; until then what it did
void Actor_AnimMoveAway(actor_t *actor, scr_animscript_t *pAnimScriptFunc)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(actor);
	const vec3_t &velocity = self->Physics.vVelocity;
	if (velocity.x * velocity.x + velocity.y * velocity.y < 1.0f)
	{
		Actor_SetAnimScript(actor, pAnimScriptFunc, 1, static_cast<ai_animmode_t>(AI_ANIM_MOVE_CODE));
	}
	else
	{
		Actor_SetAnimScript(actor, &g_animScriptTable[self->species]->move, 2, static_cast<ai_animmode_t>(AI_ANIM_MOVE_CODE));
	}
	self->bUseGoalWeight = false;
}

// 0086BB50  game/actor_animapi.cpp:445 (14052E280)
void Actor_AnimCombat(actor_t *actor)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(actor);
	Actor_CheckCollisions(actor);
	self->pPileUpActor = nullptr;  // Actor_ClearPileUp
	self->pPileUpEnt = nullptr;
	self->bUseGoalWeight = false;
	if (self->goal.fixedNode && self->exposedStartTime + 2000 <= level.time)
		self->exposedStartTime = level.time;
	Actor_SetAnimScript(actor, &g_animScriptTable[self->species]->combat, 0,
	                    self->pCloseEnt.number ? static_cast<ai_animmode_t>(AI_ANIM_MOVE_CODE) : AI_ANIM_USE_BOTH_DELTAS);
}
#endif
