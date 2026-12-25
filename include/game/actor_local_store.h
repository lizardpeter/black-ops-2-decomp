// game/: what the actors' files share, Store build.
#pragma once
#ifdef T6_STORE
#include "game/actor_store.h"
#include "game/enthandle_store.h"
#include "game/g_script_args_store.h"
#include "game/pathnode_store.h"

enum ai_orient_mode_t
{
	AI_ORIENT_DONT_CHANGE = 1,
	AI_ORIENT_TO_MOTION = 2,
	AI_ORIENT_TO_ENEMY = 3,
};
enum { AI_ANIM_MOVE_CODE = 1 };  // of ai_animmode_t

// (inlined) nullptr without one
inline gentity_t *Actor_GetTargetEntity(const StoreActor *self)
{
	unsigned short number = self->sentient->targetEnt.number;
	return number ? &g_entities[number - 1] : nullptr;
}

bool Actor_KeepClaimedNode(actor_t *self);
void Actor_PreThink(actor_t *self);
void Actor_CheckCollisions(actor_t *self);
void Actor_GetPerfectInfo(actor_t *self, sentient_t *pOther);
void Actor_CheckSurprisedBySentient(actor_t *self, sentient_t *pOther);
void Actor_UpdateSight(actor_t *self);
void Actor_UpdateThreat(actor_t *self);
void Actor_UpdateLastEnemySightPos(actor_t *self);
void Actor_KillAnimScript(actor_t *self);
void Actor_SetAnimScript(actor_t *self, scr_animscript_t *pAnimScriptFunc, unsigned char moveMode, ai_animmode_t animMode);
void Actor_AnimMoveAway(actor_t *self, scr_animscript_t *pAnimScriptFunc);
void Actor_AnimCombat(actor_t *self);
void Actor_Exposed_NonCombat_Anim(actor_t *self);
void Actor_SimplifyStateTransitions(actor_t *self);
void Path_Clear(path_t *pPath);
void Path_ClaimNode(pathnode_t *node, sentient_t *claimer);
void Path_ForceClaimNode(pathnode_t *node, sentient_t *claimer);
void Path_RelinquishNode(sentient_t *claimer, int timeUntilRelinquished);
void Sentient_ClaimNode(sentient_t *self, pathnode_t *pNode);
void Sentient_BanNearNodes(sentient_t *self);
void Sentient_NodeClaimRevoked(sentient_t *self, pathnode_t *node);
#endif
