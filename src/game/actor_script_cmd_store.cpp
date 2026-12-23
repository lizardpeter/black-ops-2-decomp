// game/actor_script_cmd.cpp, Store build: AI actors' script commands. Each comment gives the server's address and the
// Store MP's.
#define T6_SOURCE "game/actor_script_cmd.cpp"
#ifdef T6_STORE
#include "game/actor_store.h"
#include "game/g_script_args_store.h"
#include "game/pathnode_store.h"
#include "universal/com_math.h"

#include <math.h>
#include <xmmintrin.h>

extern "C" __m128 __libm_sse2_sincosf_(float angle);  // the C runtime's: the sine in lane 0, the cosine in lane 1

bool Actor_GetAnglesToLikelyEnemyPath(actor_t *self);
int Actor_PushState(actor_t *self, ai_state_t eNewState);
void Actor_KillAnimScript(actor_t *self);
int Actor_TrimPathToAttack(actor_t *self);
void Actor_UpdateAnglesAndDelta(actor_t *self);
void Actor_DoMove(actor_t *self);
bool Actor_KeepClaimedNode(actor_t *self);
// the Store dropped the server's fourth argument, a distance
bool Actor_CanSeePointFrom(actor_t *self, const vec3_t &from, const vec3_t &to, int ignoreEntNum);
bool Actor_FindPathToNode(actor_t *self, pathnode_t *node, int suppressable, int ignoreSuppressionAtGoal);
void Actor_GetPerfectInfo(actor_t *self, sentient_t *other);
int Path_CanClaimNode(const pathnode_t *node, sentient_t *claimer);
void Sentient_ClaimNode(sentient_t *self, pathnode_t *node);
int SV_EntityContact(const vec3_t &mins, const vec3_t &maxs, const gentity_t *gEnt);
scr_anim_s Scr_GetAnim(scriptInstance_t inst, unsigned int index, XAnimTree_s *tree);
void ScrCmd_animscriptedInternal(scr_entref_t entref, int bDelayForActor);
unsigned __int64 Scr_GetFunc(scriptInstance_t inst, unsigned int index);

static StoreActor *GetActor(scr_entref_t entref)
{
	return reinterpret_cast<StoreActor *>(Actor_Get(entref));
}
static actor_t *ToActor(StoreActor *self)
{
	return reinterpret_cast<actor_t *>(self);
}

// 00889C60  game/actor_script_cmd.cpp:117 (1405411D0)
actor_t *Actor_Get(scr_entref_t entref)
{
	if (!entref.classnum && g_entities[entref.entnum].actor)
		return g_entities[entref.entnum].actor;
	Scr_ObjectError(SCRIPTINSTANCE_SERVER, "not an actor");
	return nullptr;
}

// 0088A1B0  game/actor_script_cmd.cpp:921 (140541950)
void ActorCmd_TrimPathToAttack(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (!Actor_MayReacquireMove(self))
	{
		SCR_ERROR("TrimPathToAttack may only called after calling FindReacquireDirectPath or "
		          "FindReacquireProximatePath");
	}
	Scr_AddBool(SCRIPTINSTANCE_SERVER, Actor_TrimPathToAttack(reinterpret_cast<actor_t *>(self)));
}

// 0088AEA0  game/actor_script_cmd.cpp:2876 (1405435C0)
void ActorCmd_TraverseMode(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	unsigned int mode = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	if (mode == scr_const.gravity)
		self->eTraverseMode = AI_TRAVERSE_GRAVITY;
	else if (mode == scr_const.nogravity)
		self->eTraverseMode = AI_TRAVERSE_NOGRAVITY;
	else if (mode == scr_const.noclip)
		self->eTraverseMode = AI_TRAVERSE_NOCLIP;
	else
		SCR_ERROR("traverseMode must be 'gravity', 'nogravity', or 'noclip'\n");
}

// 0088B850  game/actor_script_cmd.cpp:3256 (1405441E0)
void ActorCmd_GetAnglesToLikelyEnemyPath(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (Actor_GetAnglesToLikelyEnemyPath(reinterpret_cast<actor_t *>(self)))
		Scr_AddVector(SCRIPTINSTANCE_SERVER, self->anglesToLikelyEnemyPath);
}

// 0088BCD0  game/actor_script_cmd.cpp:3636 (140544770)
void ScrCmd_animcustom(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (!Actor_PushState(reinterpret_cast<actor_t *>(self), AIS_CUSTOMANIM))
		return;
	unsigned __int64 func = Scr_GetFunc(SCRIPTINSTANCE_SERVER, 0);
	unsigned __int64 endFunc = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		endFunc = Scr_GetFunc(SCRIPTINSTANCE_SERVER, 1);
	Actor_KillAnimScript(reinterpret_cast<actor_t *>(self));
	self->animScriptFunc = func;
	self->animScriptEndFunc = endFunc;
	Scr_SetString(&self->animScriptName, scr_const._custom);
}

// 0088CE10  game/actor_script_cmd.cpp:4556 (140546210, with Actor_SetPotentialThreat inlined)
void ActorCmd_SetPotentialThreat(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (!self)
		SCR_ERROR("illegal call to setpotentialthreat()\n");
	float yaw = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 0) * 0.017453292f;
	self->potentialThreatEnabled = true;
	float sine;
	float cosine;
	// called by hand, for the registers its private convention leaves alone
	__asm__ volatile("movss %2, %%xmm0\n\t"
	                 "callq *%3\n\t"
	                 "movss %%xmm0, %0\n\t"
	                 "shufps $1, %%xmm0, %%xmm0\n\t"
	                 "movss %%xmm0, %1"
	                 : "=m"(sine), "=m"(cosine)
	                 : "m"(yaw), "r"(&__libm_sse2_sincosf_)
	                 : "rax", "rcx", "rdx", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5",
	                   "memory");
	self->potentialThreatDir[0] = cosine;
	self->potentialThreatDir[1] = sine;
}

// (140546290)
void ActorCmd_ClearPotentialThreat(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (!self)
		SCR_ERROR("illegal call to clearpotentialthreat()\n");
	self->potentialThreatEnabled = false;
}

// 0088CF10  game/actor_script_cmd.cpp:4636 (140546390, with Actor_SetFlashed inlined)
void ActorCmd_SetFlashBanged(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	float strength = 1.0f;
	unsigned int count = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
	if (count != 1)
	{
		if (count != 2)
			return;
		strength = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	}
	if (Scr_GetInt(SCRIPTINSTANCE_SERVER, 0) && !self->flashBangImmunity)
	{
		if (strength > self->flashBangedStrength)
			self->flashBangedStrength = strength;
		self->flashBanged = 1;
		self->unknownA98 = 0;
	}
	else
	{
		self->flashBanged = 0;
		self->flashBangedStrength = 0.0f;
	}
}

// 0088D140  game/actor_script_cmd.cpp:4876 (140546760)
void ActorCmd_AllowPitchAngle(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (!self)
	{
		SCR_ERROR("AllowPitchAngle() called on non-actor\n");
		return;
	}
	self->allowPitchAngle = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0) != 0;
}

// 0088D250  game/actor_script_cmd.cpp:4952 (1405468B0)
void ActorCmd_StartScriptedAnim(scr_entref_t entref)
{
	Actor_Get(entref);
	ScrCmd_animscriptedInternal(entref, 0);
}

// 0085CFD0  game/actor.cpp:3495 (inlined)
static gentity_t *Actor_GetTargetEntity(const StoreActor *self)
{
	unsigned short number = self->sentient->targetEnt.number;
	return number ? &g_entities[number - 1] : nullptr;
}

// 0088A0B0  game/actor_script_cmd.cpp:857 (140541720, with Actor_Exposed_UseReacquireNode inlined)
void ActorCmd_UseReacquireNode(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (Actor_KeepClaimedNode(ToActor(self)))
		SCR_ERROR("cannot change node when keepclaimednode is set");
	pathnode_t *node = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
	gentity_t *target = Actor_GetTargetEntity(self);
	bool used = false;
	if (target && self->eState[self->stateLevel] == AIS_EXPOSED && Path_CanClaimNode(node, self->sentient))
	{
		vec3_t eye = {{node->vOrigin.x, node->vOrigin.y, node->vOrigin.z + 64.0f}};
		vec3_t point;
		Actor_GetTargetLookPosition(self, point);
		if (Actor_CanSeePointFrom(ToActor(self), eye, point, target->s.number) &&
		    Actor_FindPathToNode(ToActor(self), node, 0, 0))
		{
			Sentient_ClaimNode(self->sentient, node);
			self->iPotentialReacquireNodeCount = 0;
			self->eSubState[self->stateLevel] = STATE_EXPOSED_REACQUIRE_MOVE;
			used = true;
		}
	}
	Scr_AddBool(SCRIPTINSTANCE_SERVER, used);
}

// 0088A200  game/actor_script_cmd.cpp:943 (1405419F0, with Actor_Exposed_StartReacquireMove inlined)
void ActorCmd_ReacquireMove(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (!Actor_MayReacquireMove(self))
	{
		SCR_ERROR("ReacquireMove may only called after calling FindReacquireDirectPath or FindReacquireProximatePath");
	}
	self->TrimInfo.iIndex = 0;
	self->TrimInfo.iDelta = 0;
	bool moves = Actor_GetTargetEntity(self) && self->eState[self->stateLevel] == AIS_EXPOSED && self->Path.wPathLen > 0;
	if (moves)
		self->eSubState[self->stateLevel] = STATE_EXPOSED_REACQUIRE_MOVE;
	Scr_AddBool(SCRIPTINSTANCE_SERVER, moves);
}

// 0088A2C0  game/actor_script_cmd.cpp:1271 (140541BB0, with Actor_SetLookAtAnimNodes inlined: the server's also
// starts the animations)
void ActorCmd_SetLookAtAnimNodes(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	// the tree is only read by the server's asserts
	scr_anim_s straight = Scr_GetAnim(SCRIPTINSTANCE_SERVER, 0, nullptr);
	scr_anim_s left = Scr_GetAnim(SCRIPTINSTANCE_SERVER, 1, nullptr);
	scr_anim_s right = Scr_GetAnim(SCRIPTINSTANCE_SERVER, 2, nullptr);
	self->lookAtInfo.animLookAtStraight = straight.index;
	self->lookAtInfo.animLookAtLeft = left.index;
	self->lookAtInfo.animLookAtRight = right.index;
	self->lookAtInfo.fLookAtAnimBlendRate = 0.0f;
	self->lookAtInfo.fLookAtLimitBlendRate = 0.0f;
	self->lookAtInfo.iLookAtBlendEndTime = level.time;
	self->lookAtInfo.bLookAtSetup = true;
}

// 0088A320  game/actor_script_cmd.cpp:1302 (140541C30, with Actor_SetLookAt inlined)
void ActorCmd_SetLookAt(scr_entref_t entref)
{
	const float MIN_TURN_ACCEL = 20.0f;  // name made up
	StoreActor *self = GetActor(entref);
	if (!self->lookAtInfo.bLookAtSetup)
		SCR_ERROR("LookAt Called without setLookAtAnimNodes being called first.");
	vec3_t position;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, position);
	float turnAccel = 0.0f;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		turnAccel = Scr_GetFloat(SCRIPTINSTANCE_SERVER, 1);
	self->lookAtInfo.vLookAtPos = position;
	if (turnAccel > MIN_TURN_ACCEL)
		self->lookAtInfo.fLookAtTurnAccel = turnAccel;
	self->lookAtInfo.bDoLookAt = true;
	if (self->lookAtInfo.fLookAtTurnAccel < MIN_TURN_ACCEL)
		self->lookAtInfo.fLookAtTurnAccel = MIN_TURN_ACCEL;
}

// game/actor_senses.cpp's SentientInfo (inlined): what the actor knows of another
static sentient_info_t *SentientInfo(StoreActor *self, const sentient_t *enemy)
{
	return &self->sentientInfo[enemy - level.sentients];
}

// 0088A5F0  game/actor_script_cmd.cpp:1558 (140542130)
void ActorCmd_LastKnownTime(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	gentity_t *enemy = Scr_GetEntity(0);
	if (enemy->sentient)
	{
		Scr_AddInt(SCRIPTINSTANCE_SERVER, SentientInfo(self, enemy->sentient)->lastKnownPosTime);
	}
	else
	{
		SCR_ERROR("'LastKnownTime' must be call on sentients\n");
		Scr_AddInt(SCRIPTINSTANCE_SERVER, 0);
	}
}

// 0088AC80  game/actor_script_cmd.cpp:2193 (140543150)
void ActorCmd_AllowedStances(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	int count = Scr_GetNumParam(SCRIPTINSTANCE_SERVER);
	self->eAllowedStances = STANCE_BAD;
	for (int i = 0; i < count; ++i)
	{
		unsigned int stance = Scr_GetConstString(SCRIPTINSTANCE_SERVER, i);
		if (stance == scr_const.stand)
			self->eAllowedStances |= STANCE_STAND;
		else if (stance == scr_const.crouch)
			self->eAllowedStances |= STANCE_CROUCH;
		else if (stance == scr_const.prone)
			self->eAllowedStances |= STANCE_PRONE;
		else
			SCR_ERROR(va("invalid stance '%s' in allowedStances()\n", SL_ConvertToString(stance)));
	}
	if (self->eAllowedStances == STANCE_BAD)
	{
		self->eAllowedStances = STANCE_ANY;
		SCR_ERROR("no allowed stances given");
	}
}

// server/sv_game.cpp's SV_DObjInitServerTime with xanim/xanim.cpp's DObjInitServerTime (inlined): the entity's
// animations up to a time
struct XAnimState
{
	float currentAnimTime;
	float oldTime;
	short cycleCount;
	short oldCycleCount;
	float goalTime;
	float goalWeight;
	float weight;
	float rate;
	bool instantWeightChange;
};
struct XAnimTree_s
{
	void *anims;
	unsigned short children;
	// not read further yet
};
struct DObj
{
	XAnimTree_s *tree;
	unsigned char unknown8[0x90 - 8];
};
extern "C" unsigned char objBuf[];  // DObj [], as cl_parse.h declares it
extern short serverObjMap[MAX_GENTITIES];
void XAnimUpdateOldTime(DObj *obj, unsigned int infoIndex, XAnimState *syncState, float dtime, bool parentHasTimeForParent,
                        bool *childHasTimeForParent);
static void SV_DObjInitServerTime(const gentity_t *ent, float dtime)
{
	short handle = serverObjMap[ent->s.number];
	if (!handle)
		return;
	DObj *obj = &reinterpret_cast<DObj *>(objBuf)[handle];
	if (!obj->tree || !obj->tree->children)
		return;
	XAnimState syncState;
	syncState.currentAnimTime = 0.0f;
	syncState.cycleCount = 0;
	bool childHasTime;
	XAnimUpdateOldTime(obj, obj->tree->children, &syncState, dtime, true, &childHasTime);
}

// 0088BA20  game/actor_script_cmd.cpp:3433 (1405443B0, with Actor_PredictOriginAndAngles inlined): one 50 ms frame on
void ActorCmd_PredictOriginAndAngles(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (self->ent->tagInfo)
		SCR_ERROR("cannot predict when linked to an entity");
	if (self->eScriptSetAnimMode == AI_ANIM_NOPHYSICS)
		SCR_ERROR("cannot predict when using no physics");
	self->eAnimMode = self->eScriptSetAnimMode ? self->eScriptSetAnimMode : AI_ANIM_USE_BOTH_DELTAS;
	self->bUseGoalWeight = true;
	const gentity_t *ent = self->ent;
	Actor_UpdateAnglesAndDelta(ToActor(self));
	Actor_DoMove(ToActor(self));
	SV_DObjInitServerTime(ent, 0.05f);
}

// 0088B890  game/actor_script_cmd.cpp:3396 (140544220, with Actor_SetDesiredAngles inlined): there in one 50 ms frame
void ActorCmd_LerpPosition(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (self->eScriptSetAnimMode != AI_ANIM_NOPHYSICS)
		SCR_ERROR("cannot lerp position if animMode is not 'nophysics'");
	gentity_t *ent = self->ent;
	vec3_t origin;
	vec3_t angles;
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 0, origin);
	Scr_GetVector(SCRIPTINSTANCE_SERVER, 1, angles);
	ent->currentAngles = angles;
	self->CodeOrient.fDesiredLookPitch = AngleNormalize360(ent->currentAngles.x);
	self->CodeOrient.fDesiredLookYaw = AngleNormalize360(ent->currentAngles.y);
	self->CodeOrient.fDesiredBodyYaw = self->CodeOrient.fDesiredLookYaw;
	self->Physics.vVelocity.x = (origin.x - ent->currentOrigin.x) * 20.0f;
	self->Physics.vVelocity.y = (origin.y - ent->currentOrigin.y) * 20.0f;
	self->Physics.vVelocity.z = (origin.z - ent->currentOrigin.z) * 20.0f;
	self->Physics.vWishDelta = vec3_t{{0.0f, 0.0f, 0.0f}};
	ent->currentOrigin = origin;
	self->Physics.groundEntNum = MAX_GENTITIES - 1;
}

// universal/com_math.cpp's vectoyaw (inlined): the angle of a direction in the plane, 0 to 360
static float vectoyaw(float x, float y)
{
	if (y == 0.0f && x == 0.0f)
		return 0.0f;
	float yaw = atan2f(y, x) * 57.295776f;
	return yaw + (yaw < 0.0f ? 360.0f : 0.0f);
}

// 0088BB90  game/actor_script_cmd.cpp:3517 (1405445A0): which way faces what it bumped into
void ActorCmd_GetHitYaw(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (self->Physics.iHitEntnum == MAX_GENTITIES - 1)
		SCR_ERROR("nothing was hit");
	Scr_AddFloat(SCRIPTINSTANCE_SERVER, vectoyaw(-self->Physics.vHitNormal.x, -self->Physics.vHitNormal.y));
}

// 0088C480  game/actor_script_cmd.cpp:4051 (140544FF0, with Actor_ClearKeepClaimedNode and Actor_SetScriptGoalVolume
// inlined)
void ActorCmd_SetGoalVolume(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	if (self->goal.scriptGoalEnt.number)
		SCR_ERROR("cannot set goal volume when a goal entity is set");
	gentity_t *volume = Scr_GetEntity(0);
	const vec3_t &goal = self->goal.scriptGoal.pos;
	if (!SV_EntityContact(goal, goal, volume))
	{
		SCR_ERROR(va("cannot set goal volume which does not contain goal position (goal pt %f, %f, %f)", goal.x,
		             goal.y, goal.z));
	}
	self->keepClaimedNode = false;
	self->keepClaimedNodeIfValid = false;
	self->arrivalNotifyRequested = 0;
	self->animscriptOverrideRunTo = 0;
	self->goal.scriptGoal.volume = volume;
}

// 0088CEA0  game/actor_script_cmd.cpp:4610 (1405462E0)
void ActorCmd_GetPerfectInfo(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	gentity_t *other = Scr_GetEntity(0);
	if (!other->sentient)
		SCR_ERROR("Entity provided to GetPerfectInfo is not a sentient");
	Actor_GetPerfectInfo(ToActor(self), other->sentient);
}

// 0088D0B0  game/actor_script_cmd.cpp:4830 (1405466A0): it looks at its first argument as often as there are arguments
extern unsigned short *const g_AISpeciesNames[4];
void ActorCmd_SetTalkToSpecies(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	unsigned int species = 0;
	for (unsigned int i = 0; i < Scr_GetNumParam(SCRIPTINSTANCE_SERVER); ++i)
	{
		unsigned int name = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
		if (name == scr_const.all)
		{
			self->flags.talkToSpecies = 0x1F;
			return;
		}
		for (int j = 0; j < 4; ++j)
		{
			if (name == *g_AISpeciesNames[j])
			{
				species |= 1 << j;
				break;
			}
		}
	}
	self->flags.talkToSpecies = species;
}

// bgame/bg_actor.cpp: the animation states' names and their numbers
struct ActorAnimStateName  // name made up
{
	unsigned short *name;
	unsigned long long unknown8;
};
extern ActorAnimStateName store_actorAnimStates[47];  // name made up

// 009220E0  bgame/bg_actor.cpp (inlined): 0 for a name that isn't one
static int BG_Actor_GetAnimStateIndex(unsigned short name)
{
	for (int i = 0; i < 47; ++i)
	{
		if (*store_actorAnimStates[i].name == name)
			return i;
	}
	return 0;
}

// 0088D1F0  game/actor_script_cmd.cpp:4917 (140546820, with BG_Actor_SetAnimState inlined): 0x100 flips so that the same
// state starts again
void ActorCmd_SetAnimState(scr_entref_t entref)
{
	StoreActor *self = GetActor(entref);
	int state = BG_Actor_GetAnimStateIndex(Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0));
	int subState = 0;
	if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) > 1)
		subState = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	entityState_s *es = &self->ent->s;
	es->actorAnimState.subState = static_cast<unsigned char>(subState);
	es->actorAnimState.state = static_cast<unsigned short>((~es->actorAnimState.state & 0x100) | state);
}

// 0040D470  bgame/bg_animstatedef.cpp:662 (inlined): -2 for a state the definition doesn't have
static int BG_AnimStateDef_GetAnimSubStateCount(const entityState_s *es, unsigned short stateName)
{
	const AnimStateDef *def = aiIndexMap[static_cast<unsigned char>(es->lerp.u.actor.aiType)];
	for (int i = 0; i < def->size; ++i)
	{
		if (def->states[i].name == stateName)
			return def->states[i].size;
	}
	return -2;
}

// 0088D8F0  game/actor_script_cmd.cpp:5644 (140547BF0)
void ActorCmd_GetAnimSubStateCountFromASD(scr_entref_t entref)
{
	const entityState_s *es = &GetActor(entref)->ent->s;
	unsigned short state = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	int count = BG_AnimStateDef_GetAnimSubStateCount(es, state);
	if (count == -2)
	{
		const AnimStateDef *def = aiIndexMap[static_cast<unsigned char>(es->lerp.u.actor.aiType)];
		SCR_ERROR(va("ActorCmd_GetAnimSubStateCountFromASD: state '%s' not found in AnimStateDef '%s'",
		             SL_ConvertToString(state), SL_ConvertToString(def->name)));
	}
	Scr_AddInt(SCRIPTINSTANCE_SERVER, count);
}

// (1405350D0)  game/actor_fields.cpp: the string becomes its index in the table
extern unsigned short *g_actorAlertLevels[4];  // name made up
struct StoreActorAlert
{
	unsigned char unknown0[0xAEC];
	int alertLevel;
};
struct actor_fields_s;
void ActorScr_SetAlertLevel(actor_t *self, const actor_fields_s *)
{
	unsigned int level_ = Scr_GetConstString(SCRIPTINSTANCE_SERVER, 0);
	for (int i = 0; i < 4; ++i)
	{
		if (level_ == *g_actorAlertLevels[i])
		{
			reinterpret_cast<StoreActorAlert *>(self)->alertLevel = i;
			return;
		}
	}
	SCR_ERROR(va("unknown alert level '%s'\n", SL_ConvertToString(level_)));
}
#endif
