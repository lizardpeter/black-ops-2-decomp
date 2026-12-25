// game/actor_exposed.cpp, Store build: an actor out of cover. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "game/actor_exposed.cpp"
#ifdef T6_STORE
#include "game/actor_local_store.h"

// 00873860  game/actor_exposed.cpp (140534370)
void Actor_Exposed_NonCombat_Anim(actor_t *actor)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(actor);
	if (Actor_GetTargetEntity(self))
	{
		Actor_AnimCombat(actor);
	}
	else
	{
		scr_animscript_t *stop = &g_animScriptTable[self->species]->stop;  // Actor_GetStopAnim
		// 0086B800 Actor_AnimStop, inlined
		Actor_CheckCollisions(actor);
		if (self->pCloseEnt.number)
		{
			Actor_AnimMoveAway(actor, stop);
		}
		else
		{
			Actor_SetAnimScript(actor, stop, 0, static_cast<ai_animmode_t>(AI_ANIM_MOVE_CODE));
			self->bUseGoalWeight = false;
		}
	}
	if (self->sentient && self->sentient->syncedMeleeEnt.number)
		self->CodeOrient.eMode = AI_ORIENT_DONT_CHANGE;
	else
		self->CodeOrient.eMode = AI_ORIENT_TO_ENEMY;
}
#endif
