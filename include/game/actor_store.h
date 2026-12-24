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
	// goalPosChanged ..: not read yet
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
	unsigned char unknown38[0xF4 - 0x38];
	int iHitEntnum;
	vec3_t vHitOrigin;
	vec3_t vHitNormal;
	// bStuck ..: not read yet
};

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
	unsigned char unknown50[0x1A4 - 0x50];
	int allowPitchAngle;                        // orientation
	unsigned char unknown1A8[0x1C0 - 0x1A8];
	ai_orient_t CodeOrient;
	unsigned char unknown1D0[0x284 - 0x1D0];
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
	unsigned char unknown4E0[0x5C8 - 0x4E0];
	int eAllowedStances;                        // anim: ai_stance_e
	unsigned char unknown5CC[0x5E0 - 0x5CC];
	unsigned __int64 animScriptFunc;            // anim.AnimScriptSpecific
	unsigned __int64 animScriptEndFunc;
	unsigned short animScriptName;
	unsigned char unknown5F2[0x5F8 - 0x5F2];
	ai_traverse_mode_t eTraverseMode;
	unsigned char unknown5FC[0x600 - 0x5FC];
	bool bUseGoalWeight;
	unsigned char unknown601[0x604 - 0x601];
	int eAnimMode;
	int eScriptSetAnimMode;
	unsigned char unknown60C[0x61C - 0x60C];
	path_t Path;                                // navigation
	path_trim_t TrimInfo;
	unsigned char unknownA38[0xA98 - 0xA38];
	int unknownA98;
	unsigned char unknownA9C[0xAF0 - 0xA9C];
	int combatMode;                             // combat (CombatMode)
	unsigned char unknownAF4[0xB00 - 0xAF4];
	bool doingAmbush;
	unsigned char unknownB01[0xB4C - 0xB01];
	bool potentialThreatEnabled;                // potentialThreat
	unsigned char unknownB4D[3];
	float potentialThreatDir[2];
	unsigned char unknownB58[0xC08 - 0xB58];
	int flashBanged;                            // flashBanged, flashBangedStrength, flashImmunity: descriptive
	float flashBangedStrength;
	int flashBangImmunity;
	unsigned char unknownC14[0xC40 - 0xC14];
	ActorGoal goal;
	unsigned char unknownCB0[0xDB0 - 0xCB0];
	sentient_info_t sentientInfo[72];
	unsigned char unknown1D70[0x1DF0 - 0x1D70];
	actor_physics_t Physics;
};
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
