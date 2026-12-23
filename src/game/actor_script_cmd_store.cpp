// game/actor_script_cmd.cpp and game/pathnode.cpp, Store build: AI actors' script commands. Each comment gives the
// server's address and the Store MP's.
#define T6_SOURCE "game/actor_script_cmd.cpp"
#ifdef T6_STORE
#include "game/g_script.h"

#include <xmmintrin.h>

extern "C" __m128 __libm_sse2_sincosf_(float angle);  // the C runtime's: the sine in lane 0, the cosine in lane 1

enum ai_state_t { AIS_CUSTOMANIM = 10 };  // the state animcustom pushes
enum ai_traverse_mode_t
{
	AI_TRAVERSE_GRAVITY = 1,
	AI_TRAVERSE_NOGRAVITY = 2,
	AI_TRAVERSE_NOCLIP = 3,
};

// The actor's fields these commands touch, at the Store's offsets
struct StoreActor
{
	unsigned char unknown0[0x1A4];
	int allowPitchAngle;                        // orientation
	unsigned char unknown1A8[0x4D4 - 0x1A8];
	vec3_t anglesToLikelyEnemyPath;             // sight
	unsigned char unknown4E0[0x5E0 - 0x4E0];
	unsigned __int64 animScriptFunc;            // anim.AnimScriptSpecific
	unsigned __int64 animScriptEndFunc;
	unsigned short animScriptName;
	unsigned char unknown5F2[0x5F8 - 0x5F2];
	ai_traverse_mode_t eTraverseMode;
	unsigned char unknown5FC[0x99C - 0x5FC];
	short wPathLen;                             // Path
	unsigned char unknown99E[0xA34 - 0x99E];
	int pathForbidsReacquire;                   // name made up: Actor_MayReacquireMove's second condition
	unsigned char unknownA38[0xA98 - 0xA38];
	int unknownA98;
	unsigned char unknownA9C[0xB4C - 0xA9C];
	bool potentialThreatEnabled;                // potentialThreat
	unsigned char unknownB4D[3];
	float potentialThreatDir[2];
	unsigned char unknownB58[0xC08 - 0xB58];
	int flashBanged;                            // flashBanged, flashBangedStrength, flashImmunity: descriptive
	float flashBangedStrength;
	int flashBangImmunity;
};
static_assert(__builtin_offsetof(StoreActor, eTraverseMode) == 0x5F8, "actor_t.anim.eTraverseMode");
static_assert(__builtin_offsetof(StoreActor, potentialThreatEnabled) == 0xB4C, "actor_t.potentialThreat");

bool Actor_GetAnglesToLikelyEnemyPath(actor_t *self);
int Actor_PushState(actor_t *self, ai_state_t eNewState);
void Actor_KillAnimScript(actor_t *self);
int Actor_TrimPathToAttack(actor_t *self);
void ScrCmd_animscriptedInternal(scr_entref_t entref, int bDelayForActor);
unsigned __int64 Scr_GetFunc(scriptInstance_t inst, unsigned int index);

static StoreActor *GetActor(scr_entref_t entref)
{
	return reinterpret_cast<StoreActor *>(Actor_Get(entref));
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
	if (self->wPathLen > 0 && !self->pathForbidsReacquire)  // !Actor_MayReacquireMove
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

// game/pathnode.cpp
struct pathnode_t
{
	int type;               // constant
	int spawnflags;
	unsigned char unknown8[0x78 - 8];
	short turretEntNumber;  // dynamic
	unsigned char unknown7A[0xB0 - 0x7A];
};
static_assert(sizeof(pathnode_t) == 0xB0, "pathnode_t");
struct GameWorldPath
{
	const char *name;
	unsigned int nodeCount;
	pathnode_t *nodes;
};
extern GameWorldPath *gameWorldCurrent;
enum { NODE_TURRET = 0x13 };

// 00898260  game/pathnode.cpp:3091 (140552600)
pathnode_t *Scr_GetPathnode(scriptInstance_t inst, unsigned int index)
{
	scr_entref_t entref = Scr_GetEntityRef(SCRIPTINSTANCE_SERVER, index);
	if (entref.classnum == 2)
		return &gameWorldCurrent->nodes[entref.entnum];
	Scr_ParamError(SCRIPTINSTANCE_SERVER, index, "not a pathnode");
	return nullptr;
}

// 0089C750  game/pathnode.cpp:802 (14054E690)
void Scr_UnsetTurretNode()
{
	pathnode_t *node = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
	if (node->type != NODE_TURRET)
	{
		SCR_ERROR("Can only do this call for node_turret");
		return;
	}
	node->turretEntNumber = -1;
}

// 0089D4C0  game/pathnode.cpp:2864 (140551D90): with no arguments, or more than two, it writes through null
void Scr_SetEnableNode()
{
	pathnode_t *node = nullptr;
	int enable = 1;
	switch (Scr_GetNumParam(SCRIPTINSTANCE_SERVER))
	{
	case 2:
		enable = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
		// fall through
	case 1:
		node = Scr_GetPathnode(SCRIPTINSTANCE_SERVER, 0);
		break;
	}
	if (enable)
		node->spawnflags &= ~0x200;
	else
		node->spawnflags |= 0x200;
}
#endif
