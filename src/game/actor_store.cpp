// game/actor.cpp, Store build: what every AI actor does in a frame. Each comment gives the server's address and the Store
// MP's.
#define T6_SOURCE "game/actor.cpp"
#ifdef T6_STORE
#include "game/actor_local_store.h"

int SV_EntityContact(const vec3_t &mins, const vec3_t &maxs, const gentity_t *gEnt);
extern int threatUpdateCount;

// 00861A60  game/actor.cpp:1361 (140522FC0): whether the actor's node stays its own; one that is only kept while it is valid
// has to be within the goal
bool Actor_KeepClaimedNode(actor_t *actor)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(actor);
	if (self->keepClaimedNode)
		return true;
	if (!self->keepClaimedNodeIfValid)
		return false;
	if (const pathnode_t *node = self->sentient->pClaimedNode)
	{
		const actor_goal_s &goal = self->goal.codeGoal;
		float z = node->vOrigin.z - goal.pos.z;
		if (z * z <= goal.height * goal.height)
		{
			float x = goal.pos.x - node->vOrigin.x;
			float y = goal.pos.y - node->vOrigin.y;
			if (x * x + y * y <= goal.radius * goal.radius)
			{
				if (!goal.volume || SV_EntityContact(node->vOrigin, node->vOrigin, goal.volume))
					return true;
			}
		}
	}
	self->keepClaimedNodeIfValid = false;
	return false;
}

// 00861C90  game/actor.cpp:1461 (140523080): once a frame
void Actor_PreThink(actor_t *actor)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(actor);
	if (self->preThinkTime == level.time)
		return;
	self->preThinkTime = level.time;
	if (self->pFavoriteEnemy.number)
		Actor_GetPerfectInfo(actor, &g_sentients[self->pFavoriteEnemy.number - 1]);
	if (self->eSubState[self->stateLevel] == 100 && !Actor_GetTargetEntity(self))  // STATE_EXPOSED_COMBAT
	{
		++threatUpdateCount;
		self->threatUpdateTime = level.time;
	}
	self->prevRelativeDir = self->relativeDir;
	self->gunBlockedByWall = false;
	self->relativeDir = 0;
	Actor_UpdateSight(actor);
	Actor_UpdateThreat(actor);
	Actor_UpdateLastEnemySightPos(actor);
}

// 0085F460  game/actor.cpp:7096 (14052C440): the first other actor that stands in this one's way. One at its node or
// cowering only gives way to those that ran into something without a sentient.
void Actor_CheckCollisions(actor_t *actor)
{
	StoreActor *self = reinterpret_cast<StoreActor *>(actor);
	if (self->pCloseEnt.number)
		return;
	const gentity_t *ent = self->ent;
	bool settled = self->pAnimScriptFunc == &g_animScriptTable[self->species]->grenade_cower;
	if (!settled)
	{
		// Actor_PointNearClaimNode
		if (const pathnode_t *node = self->sentient->pClaimedNode)
		{
			float z = ent->currentOrigin.z - node->vOrigin.z;
			float x = self->nodeOffsetPos.x - ent->currentOrigin.x;
			float y = self->nodeOffsetPos.y - ent->currentOrigin.y;
			settled = z * z <= 6400.0f && y * y + x * x <= 225.0f;
		}
	}
	StoreActor *actors = reinterpret_cast<StoreActor *>(level.actors);
	for (int i = 0; i < 32; ++i)
	{
		StoreActor *other = &actors[i];
		if (!(other->flags.allBits & 1) || other == self)  // in use
			continue;
		if (settled && !level.gentities[other->Physics.iHitEntnum].sentient)
			continue;
		const gentity_t *otherEnt = other->sentient->ent;
		float z = otherEnt->currentOrigin.z - ent->currentOrigin.z;
		if (z * z > 6400.0f)
			continue;
		float y = ent->currentOrigin.y - otherEnt->currentOrigin.y;
		float x = ent->currentOrigin.x - otherEnt->currentOrigin.x;
		if (y * y + x * x > 900.0f)
			continue;
		self->pCloseEnt.setEnt(other->ent);
		return;
	}
}
#endif
