// game/actor.h, Store build: an AI actor, as far as reconstructed code reads it, at the Store's offsets.
#pragma once
#ifdef T6_STORE
#include "bgame/bg_animstatedef_store.h"
#include "game_mp/g_local_mp.h"

struct pathnode_t;

enum ai_state_t
{
	AIS_EXPOSED = 1,
	AIS_CUSTOMANIM = 10,  // the state animcustom pushes
};
enum ai_substate_t { STATE_EXPOSED_REACQUIRE_MOVE = 0x66 };
enum ai_traverse_mode_t
{
	AI_TRAVERSE_GRAVITY = 1,
	AI_TRAVERSE_NOGRAVITY = 2,
	AI_TRAVERSE_NOCLIP = 3,
};
enum ai_animmode_t
{
	AI_ANIM_USE_BOTH_DELTAS = 4,
	AI_ANIM_NOPHYSICS = 8,
};
enum ai_stance_e
{
	STANCE_BAD = 0,
	STANCE_STAND = 1,
	STANCE_CROUCH = 2,
	STANCE_PRONE = 4,
	STANCE_ANY = 7,
};

enum CombatMode
{
	AI_COMBAT_COVER = 0,
	AI_COMBAT_NO_COVER = 1,
	AI_COMBAT_COVER_ONLY = 2,
	AI_COMBAT_AMBUSH = 3,
	AI_COMBAT_AMBUSH_NODES_ONLY = 4,
	AI_COMBAT_EXPOSED_NODES_ONLY = 5,
	AI_COMBAT_ANY_EXPOSED_NODES_ONLY = 6,
};

struct ai_orient_t
{
	int eMode;  // ai_orient_mode_t
	float fDesiredLookPitch;
	float fDesiredLookYaw;
	float fDesiredBodyYaw;
};

struct ActorLookAtInfo
{
	vec3_t vLookAtPos;
	float fLookAtTurnAngle;
	float fLookAtTurnSpeed;
	float fLookAtTurnAccel;
	float fLookAtAnimYawLimit;
	float fLookAtYawLimit;
	unsigned short animLookAtStraight;
	unsigned short animLookAtLeft;
	unsigned short animLookAtRight;
	bool bDoLookAt;
	bool bLookAtSetup;
	int iLookAtBlendEndTime;
	float fLookAtAnimBlendRate;
	float fLookAtLimitBlendRate;
};
static_assert(sizeof(ActorLookAtInfo) == 0x34, "ActorLookAtInfo");

struct path_trim_t
{
	int iIndex;
	int iDelta;
};

struct actor_goal_s
{
	vec3_t pos;
	vec3_t ang;
	float radius;
	float height;
	pathnode_t *node;
	gentity_t *volume;
};
static_assert(sizeof(actor_goal_s) == 0x30, "actor_goal_s");

struct ActorGoal
{
	actor_goal_s codeGoal;
	int codeGoalSrc;  // aiGoalSources
	actor_goal_s scriptGoal;
	EntHandle scriptGoalEnt;
	unsigned char unknown6C[3];  // goalPosChanged ..
	bool fixedNode;
};

struct sentient_info_t
{
	unsigned char VisCache[0xC];
	int iLastAttackMeTime;
	int lastKnownPosTime;
	int attackTime;
	bool surprised;
	vec3_t vLastKnownPos;
	pathnode_t *pLastKnownNode;
	int iPathTestTime;
	bool bPathTestResult;
};
static_assert(sizeof(sentient_info_t) == 0x38, "sentient_info_t");

struct actor_physics_t
{
	vec3_t vOrigin;
	vec3_t vVelocity;
	unsigned short groundEntNum;
	int iFootstepTimer;
	int bHasGroundPlane;
	float groundplaneSlope;
	int iSurfaceType;
	vec3_t vWishDelta;
	int bIsAlive;
	unsigned char unknown3C[0xF4 - 0x3C];
	int iHitEntnum;
	vec3_t vHitOrigin;
	vec3_t vHitNormal;
	// bStuck ..: not read yet
};

// An animation script: its functions, as the script VM numbers them, and its name
struct scr_animscript_t
{
	unsigned __int64 func;
	unsigned __int64 endFunc;
	unsigned short name;
};
static_assert(sizeof(scr_animscript_t) == 0x18, "scr_animscript_t (Store)");
struct AnimScriptList
{
	scr_animscript_t combat;
	scr_animscript_t concealment_crouch;
	scr_animscript_t concealment_prone;
	scr_animscript_t concealment_stand;
	scr_animscript_t cover_arrival;
	scr_animscript_t cover_crouch;
	scr_animscript_t cover_left;
	scr_animscript_t cover_prone;
	scr_animscript_t cover_right;
	scr_animscript_t cover_stand;
	scr_animscript_t death;
	scr_animscript_t grenade_return_throw;
	scr_animscript_t init;
	scr_animscript_t pain;
	scr_animscript_t react;
	scr_animscript_t move;
	scr_animscript_t scripted;
	scr_animscript_t stop;
	scr_animscript_t grenade_cower;
	scr_animscript_t flashed;
	// jump ..: not read yet
};
extern AnimScriptList *g_animScriptTable[];  // by species

// The actor's fields these commands touch, at the Store's offsets
struct StoreActor
{
	union
	{
		struct
		{
			unsigned int unknown0 : 6;  // inuse .. ikPriority; one flag more than the server's
			unsigned int talkToSpecies : 5;
		};
		unsigned int allBits;
	} flags;
	gentity_t *ent;
	sentient_t *sentient;
	int species;
	ai_state_t eState[6];                       // state
	int eSubState[6];
	unsigned int stateLevel;
	int iStateTime;
	int preThinkTime;
	struct
	{
		int eTransition;                        // ai_state_transition_t
		int eState;
	} transitions[13];
	unsigned int transitionCount;
	unsigned char unknownC4[0x1A4 - 0xC4];
	int allowPitchAngle;                        // orientation
	unsigned char unknown1A8[0x1B4 - 0x1A8];
	unsigned char relativeDir;
	unsigned char prevRelativeDir;
	unsigned char unknown1B6;
	bool gunBlockedByWall;
	unsigned char unknown1B8[0x1C0 - 0x1B8];
	ai_orient_t CodeOrient;
	unsigned char unknown1D0[0x204 - 0x1D0];
	int deathContents;                          // painDeath
	unsigned char unknown208[0x284 - 0x208];
	ActorLookAtInfo lookAtInfo;
	int arrivalNotifyRequested;                 // arrivalInfo
	int animscriptOverrideRunTo;
	unsigned char unknown2C0[0x34C - 0x2C0];
	bool requestDifferentCover;                 // nodeSelect
	bool keepClaimedNode;
	bool keepClaimedNodeIfValid;
	unsigned char unknown34F[0x3A0 - 0x34F];
	int iPotentialReacquireNodeCount;
	unsigned char unknown3A4[0x4D4 - 0x3A4];
	vec3_t anglesToLikelyEnemyPath;             // sight
	int faceLikelyEnemyPathNeedCheckTime;
	unsigned char unknown4E4[0x5C8 - 0x4E4];
	int eAllowedStances;                        // anim: ai_stance_e
	unsigned short AnimScriptHandle;            // anim: the thread its animscript runs in
	scr_animscript_t *pAnimScriptFunc;
	scr_animscript_t *pPrevAnimScriptFunc;
	unsigned __int64 animScriptFunc;            // anim.AnimScriptSpecific
	unsigned __int64 animScriptEndFunc;
	unsigned short animScriptName;
	unsigned char unknown5F2[0x5F8 - 0x5F2];
	ai_traverse_mode_t eTraverseMode;
	unsigned char unknown5FC[2];
	bool prevAnimScriptTerminated;
	unsigned char unknown5FF;
	bool bUseGoalWeight;
	unsigned char unknown601[0x604 - 0x601];
	int eAnimMode;
	int eScriptSetAnimMode;
	unsigned char unknown60C[0x61C - 0x60C];
	path_t Path;                                // navigation
	path_trim_t TrimInfo;
	unsigned char unknownA38[0xA58 - 0xA38];
	struct actor_t *pPileUpActor;
	gentity_t *pPileUpEnt;
	unsigned char unknownA68[0xA7C - 0xA68];
	vec3_t nodeOffsetPos;  // where at its claimed node it stands
	unsigned char unknownA88[0xA94 - 0xA88];
	EntHandle pCloseEnt;
	int unknownA98;
	unsigned char unknownA9C[0xAA0 - 0xA9C];
	int exposedStartTime;                       // combat
	unsigned char unknownAA4[0xAF0 - 0xAA4];
	int combatMode;                             // combat (CombatMode)
	unsigned char unknownAF4[0xB00 - 0xAF4];
	bool doingAmbush;
	unsigned char unknownB01[0xB4C - 0xB01];
	bool potentialThreatEnabled;                // potentialThreat
	unsigned char unknownB4D[3];
	float potentialThreatDir[2];
	int threatUpdateTime;                       // threat
	EntHandle pFavoriteEnemy;                   // a SentientHandle, whose layout is the same
	unsigned char unknownB60[0xC08 - 0xB60];
	int flashBanged;                            // flashBanged, flashBangedStrength, flashImmunity: descriptive
	float flashBangedStrength;
	int flashBangImmunity;
	unsigned char unknownC14[0xC40 - 0xC14];
	ActorGoal goal;
	unsigned char unknownCB0[0xDB0 - 0xCB0];
	sentient_info_t sentientInfo[72];
	unsigned char unknown1D70[0x1DF0 - 0x1D70];
	actor_physics_t Physics;
	unsigned char unknown1F00[0x3300 - 0x1F00];
};
static_assert(sizeof(StoreActor) == 0x3300, "actor_t (level.actors)");
static_assert(__builtin_offsetof(StoreActor, transitionCount) == 0xC0 && __builtin_offsetof(StoreActor, gunBlockedByWall) == 0x1B7, "actor_t.state");
static_assert(__builtin_offsetof(StoreActor, pAnimScriptFunc) == 0x5D0 && __builtin_offsetof(StoreActor, prevAnimScriptTerminated) == 0x5FE, "actor_t.anim");
static_assert(__builtin_offsetof(StoreActor, pCloseEnt) == 0xA94 && __builtin_offsetof(StoreActor, exposedStartTime) == 0xAA0, "actor_t.navigation");
static_assert(__builtin_offsetof(StoreActor, pFavoriteEnemy) == 0xB5C && __builtin_offsetof(StoreActor, goal.fixedNode) == 0xCAF, "actor_t.goal");
static_assert(__builtin_offsetof(StoreActor, Physics.bIsAlive) == 0x1E28, "actor_t.Physics.bIsAlive");
static_assert(__builtin_offsetof(StoreActor, CodeOrient) == 0x1C0, "actor_t.CodeOrient");
static_assert(__builtin_offsetof(StoreActor, lookAtInfo) == 0x284, "actor_t.lookAtInfo");
static_assert(__builtin_offsetof(StoreActor, eTraverseMode) == 0x5F8, "actor_t.anim.eTraverseMode");
static_assert(__builtin_offsetof(StoreActor, TrimInfo) == 0xA30, "actor_t.navigation.TrimInfo");
static_assert(__builtin_offsetof(StoreActor, potentialThreatEnabled) == 0xB4C, "actor_t.potentialThreat");
static_assert(__builtin_offsetof(StoreActor, goal.scriptGoal) == 0xC78, "actor_t.goal.scriptGoal");
static_assert(__builtin_offsetof(StoreActor, goal.scriptGoalEnt) == 0xCA8, "actor_t.goal.scriptGoalEnt");
static_assert(__builtin_offsetof(StoreActor, sentientInfo) == 0xDB0, "actor_t.sentientInfo");
static_assert(__builtin_offsetof(StoreActor, Physics.iHitEntnum) == 0x1EE4, "actor_t.Physics.iHitEntnum");

// 0085F800  game/actor.cpp (inlined): a path that wasn't trimmed is no way to attack from
inline bool Actor_MayReacquireMove(const StoreActor *self)
{
	return self->Path.wPathLen <= 0 || self->TrimInfo.iDelta;
}

// game/actor_senses.cpp's Actor_GetTargetLookPosition (inlined): where its target's eyes are, or its middle
void G_EntityCentroid(const gentity_t *ent, vec3_t &centroid);
void Sentient_GetEyePosition(const sentient_t *self, vec3_t &eyePosition);
inline void Actor_GetTargetLookPosition(const StoreActor *self, vec3_t &position)
{
	unsigned short number = self->sentient->targetEnt.number;
	const gentity_t *target = number ? &g_entities[number - 1] : nullptr;
	if (target->sentient)
		Sentient_GetEyePosition(target->sentient, position);
	else
		G_EntityCentroid(target, position);
}

// clientscript/cscr_animtree.h: an animation as scripts name it
struct scr_anim_s
{
	unsigned short index;
	unsigned short tree;
};
static_assert(__builtin_offsetof(StoreActor, combatMode) == 0xAF0 && __builtin_offsetof(StoreActor, doingAmbush) == 0xB00,
              "StoreActor.combat");
#endif
