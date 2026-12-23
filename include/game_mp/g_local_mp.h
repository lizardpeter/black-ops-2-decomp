// game_mp/: the server game's entities and level state. Structures list their fields up to the last one
// reconstructed code uses, at the server PDB's offsets (CoDMPServer_PC) or the Store revision's (from the Store
// exes' own accesses: G_Spawn, MP 140309F60 and ZM 14030A2D0), then pad to the full size.
#pragma once

#include "bgame/bg_public.h"

// MAX_GENTITIES is 1024: entity numbers are sent in 10 bits. The last two are ENTITYNUM_WORLD and ENTITYNUM_NONE,
// so G_Spawn makes at most 1022 (bugs.tsv B0139).
enum
{
	MAX_GENTITIES = 1024,
	ENTITYNUM_WORLD = MAX_GENTITIES - 2,
	ENTITYNUM_NONE = MAX_GENTITIES - 1,
};

// q_shared.h / bg_public.h: an entity's networked state, as far as reconstructed code reads it. Everything up to
// entityShared_t's broadcastTime has no pointers, so the server PDB's offsets are the Store's too (its
// SV_SendClientMessages 1403E0DB0 reads pos.trBase at +0x18, apos.trBase +0x3C, clientLinkInfo.flags +0xBB of a gentity
// and r.linked +0xF8, r.svFlags +0xFA, r.broadcastTime +0xFC).
struct trajectory_t
{
	unsigned char trType;
	int trTime;
	int trDuration;
	vec3_t trBase;
	vec3_t trDelta;
};
static_assert(sizeof(trajectory_t) == 0x24, "trajectory_t");

struct LerpEntityState
{
	int eFlags;
	int eFlags2;
	trajectory_t pos;
	trajectory_t apos;
	union __attribute__((packed, aligned(2)))  // 0x26 bytes: the next field follows at 0x76
	{
		struct
		{
			int launchTime;
			int parentClientNum;
			int fuseTime;
			int forcedDud;
		} missile;
		struct
		{
			float factor;
		} streamerHint;
		struct
		{
			unsigned char unknown50[0x66 - 0x50];
			unsigned short aiType;
		} actor;
		struct
		{
			unsigned char unknown50[0x60 - 0x50];
			short animScriptedAnim;
			unsigned char unknown62[0x6E - 0x62];
			unsigned short aiType;
		} scriptMover;
		struct
		{
			float steerYaw;
			float bodyRoll;
			unsigned char unknown58[0x68 - 0x58];  // gunnerAngles, or a quad rotor's arms
			short bodyPitch;
		} vehicle;
		unsigned char unknown50[0x76 - 0x50];
	} u;
	short teamAndOwnerIndex;               // faction: the team in the low 4 bits
	unsigned char unknown78[0x7C - 0x78];  // clientFields
};
static_assert(sizeof(LerpEntityState) == 0x7C, "LerpEntityState");

struct clientLinkInfo_t
{
	short parentEnt;
	unsigned char tagIndex;
	unsigned char flags;
};

struct entityState_s
{
	int number;
	LerpEntityState lerp;
	int time2;
	unsigned int loopSoundId;
	unsigned char unknown88[0x90 - 0x88];  // solid, renderOptions
	union
	{
		unsigned char hardlineTeam;        // un2.hardline.team; a script mover's killcam field of view
		struct
		{
			unsigned char team;
			unsigned char perk;
			unsigned char hintString;      // an index from CS_HINTSTRINGS on
		} hardline;                        // un2.hardline: a script mover's hint
		short animState;                   // un2.animState.state: a player's vehicle's flags
		struct
		{
			int legsAnim;
			int torsoAnim;
		} anim;                            // un2.anim
	};
	unsigned char unknown98[0xB8 - 0x98];
	clientLinkInfo_t clientLinkInfo;
	int clientMask[1];  // a bit a client the entity isn't sent to
	unsigned char events[4];
	unsigned int eventParms[4];
	unsigned int eventParm;
	short eType;  // MSG_ReadDeltaEntity (Store 1403B0CA5) writes it and picks the entity's field list by it
	short groundEntityNum;
	short index;
	short otherEntityNum;
	unsigned char unknownE0[0xE4 - 0xE0];
	Weapon weapon;
	unsigned char unknownE8[0xF0 - 0xE8];
	short eventSequence;
	unsigned char surfType;
	unsigned char clientNum;
	unsigned char unknownF4[0xF6 - 0xF4];
	unsigned char scale;                   // un1: a hint string's index, or an effect's
	unsigned char unknownF7;
};
static_assert(sizeof(entityState_s) == 0xF8, "entityState_s");
static_assert(__builtin_offsetof(entityState_s, eType) == 0xD8, "entityState_s.eType");
static_assert(__builtin_offsetof(entityState_s, loopSoundId) == 0x84, "entityState_s.loopSoundId");
static_assert(__builtin_offsetof(entityState_s, clientMask) == 0xBC, "entityState_s.clientMask");
static_assert(__builtin_offsetof(entityState_s, eventParms) == 0xC4, "entityState_s.eventParms");
static_assert(__builtin_offsetof(entityState_s, otherEntityNum) == 0xDE, "entityState_s.otherEntityNum");
static_assert(__builtin_offsetof(entityState_s, weapon) == 0xE4, "entityState_s.weapon");
static_assert(__builtin_offsetof(entityState_s, clientNum) == 0xF3, "entityState_s.clientNum");
static_assert(__builtin_offsetof(entityState_s, clientLinkInfo) == 0xB8, "entityState_s.clientLinkInfo");

struct entityShared_t
{
	unsigned char linked;
	unsigned char bmodel;
	unsigned char svFlags;
	unsigned char inuse;
	int broadcastTime;
	// clientMask ..: not read yet
};

struct gclient_t;
struct actor_t;
struct gentity_t;
struct XAnimTree_s;
struct EntHandle
{
	unsigned short number;     // the entity's number and 1, 0 for none
	unsigned short infoIndex;
	void setEnt(gentity_t *ent);
};
struct sentient_t
{
	gentity_t *ent;
	int eTeam;
};
#ifdef T6_STORE
// game/g_vehicle.cpp: a vehicle's physics, as far as reconstructed code reads it (offsets from the Store's accesses)
struct NitrousVehicle
{
	unsigned char unknown0[0x22C];
	float m_brake;
	float m_hand_brake;
	float m_script_brake;
	unsigned char unknown238[0x280 - 0x238];
	struct XModel *m_xmodel;
};
static_assert(__builtin_offsetof(NitrousVehicle, m_xmodel) == 0x280, "NitrousVehicle.m_xmodel");

// game/turret.cpp: a turret's state, as far as reconstructed code reads it
struct TurretInfo
{
	bool inuse;
	int state;
	int flags;               // the mode in the low 2 bits
	unsigned char unknownC[0x58 - 0xC];
	int convergenceTime[2];  // pitch, yaw
};
static_assert(__builtin_offsetof(TurretInfo, convergenceTime) == 0x58, "TurretInfo.convergenceTime");

struct vehicle_gunner_target_t
{
	int valid;
	int unknown4;
	int targetEnt;
	int unknownC;
	vec3_t targetOrigin;
	vec3_t targetOffset;
	int unknown28;
};
static_assert(sizeof(vehicle_gunner_target_t) == 0x2C, "vehicle gunner target");

struct vehicle_turret_t
{
	float onTargetRange;
	unsigned char unknown4[0x24 - 4];
};

struct vehicle_t
{
	unsigned char unknown0[0x2DC];
	int flags;
	unsigned char unknown2E0[0x37C - 0x2E0];
	vehicle_turret_t gunnerTurrets[4];  // from its on-target range on
	unsigned char unknown40C[0x4EC - 0x40C];
	unsigned short lookAtText0;
	unsigned short lookAtText1;
	unsigned char unknown4F0[0x5A0 - 0x4F0];
	vehicle_gunner_target_t gunnerTargets[4];
	float nearGoalNotifyDist;
	unsigned char unknown654[0x730 - 0x654];
	int riders[11];  // entity numbers
	unsigned char unknown75C[0x778 - 0x75C];
	NitrousVehicle *nitrousVehicle;
};
static_assert(__builtin_offsetof(vehicle_t, nearGoalNotifyDist) == 0x650, "vehicle_t.nearGoalNotifyDist");
static_assert(__builtin_offsetof(vehicle_t, nitrousVehicle) == 0x778, "vehicle_t.nitrousVehicle");
#endif

struct gentity_t
{
	entityState_s s;
#ifdef T6_STORE
	entityShared_t r;
	vec3_t mins;   // entityShared_t: mins .. currentAngles
	vec3_t maxs;
	int contents;
	unsigned char unknown11C[0x134 - 0x11C];
	vec3_t currentOrigin;
	vec3_t currentAngles;
	EntHandle ownerNum;
	int sharedEventTime;  // r.eventTime
	unsigned char unknown154[0x158 - 0x154];
	gclient_t *client;
	actor_t *actor;
	sentient_t *sentient;
	TurretInfo *pTurretInfo;
	void *destructible;
	vehicle_t *vehicle;
	unsigned short model;
	unsigned char physicsObject;
	unsigned char unknown18B[0x18E - 0x18B];
	unsigned char handler;
	unsigned char unknown18F[0x192 - 0x18F];
	unsigned short classname;
	unsigned short target;
	unsigned short targetname;
	unsigned short script_noteworthy;
	unsigned char unknown19A[0x1A0 - 0x19A];
	int spawnflags;
	int flags;
	int eventTime;
	unsigned char unknown1AC[0x1BC - 0x1AC];
	EntHandle parent;
	int nextthink;
	int health;
	int maxHealth;
	int damage;
	unsigned char unknown1D0[0x258 - 0x1D0];
	union
	{
		int spawnerTeam;
		struct
		{
			unsigned char unknown0[0xC];
			int singleUserEntIndex;
			unsigned char perk;
			bool requireLookAt;
			bool ignoreTeam;
		} trigger;
		struct
		{
			unsigned char unknown0[0x1C];
			int team;
			unsigned char flags;
		} missile;
		struct
		{
			unsigned char unknown0[4];  // team: spawnerTeam
			int timestamp;
		} spawner;
		struct
		{
			int spawnTime;
			struct animscripted_t *scripted;
		} actorInfo;
		struct
		{
			int ammoCount;
			int clipAmmoCount;
			Weapon weapon;
		} item[2];
		unsigned char unknown258[0x2D0 - 0x258];
	};
	void *tagInfo;
	unsigned char unknown2D8[0x330 - 0x2D8];
	XAnimTree_s *pAnimTree;
	unsigned char unknown338[0x350 - 0x338];
	gentity_t *nextFree;
	unsigned char unknown358[0x368 - 0x358];
#else
	entityShared_t r;
	unsigned char unknown100[0x18C - 0xF8 - sizeof(entityShared_t)];
	int eventTime;
	unsigned char unknown190[0x30C - 0x190];
	gentity_t *nextFree;
	unsigned char unknown310[0x31C - 0x310];
#endif
};
#ifdef T6_STORE
static_assert(sizeof(gentity_t) == 0x368, "gentity_t");
static_assert(__builtin_offsetof(gentity_t, r.svFlags) == 0xFA, "gentity_t.r.svFlags");
static_assert(__builtin_offsetof(gentity_t, r.broadcastTime) == 0xFC, "gentity_t.r.broadcastTime");
static_assert(__builtin_offsetof(gentity_t, contents) == 0x118, "gentity_t.r.contents");
static_assert(__builtin_offsetof(gentity_t, vehicle) == 0x180, "gentity_t.vehicle");
static_assert(__builtin_offsetof(gentity_t, ownerNum) == 0x14C, "gentity_t.r.ownerNum");
static_assert(__builtin_offsetof(gentity_t, parent) == 0x1BC, "gentity_t.parent");
static_assert(__builtin_offsetof(gentity_t, trigger.singleUserEntIndex) == 0x264, "gentity_t.trigger.singleUserEntIndex");
static_assert(__builtin_offsetof(gentity_t, actorInfo.scripted) == 0x260, "gentity_t.actorInfo.scripted");
static_assert(__builtin_offsetof(gentity_t, pAnimTree) == 0x330, "gentity_t.pAnimTree");
static_assert(__builtin_offsetof(gentity_t, classname) == 0x192, "gentity_t.classname");
static_assert(__builtin_offsetof(gentity_t, eventTime) == 0x1A8, "gentity_t.eventTime");
static_assert(__builtin_offsetof(gentity_t, nextthink) == 0x1C0, "gentity_t.nextthink");
static_assert(__builtin_offsetof(gentity_t, tagInfo) == 0x2D0, "gentity_t.tagInfo");
static_assert(__builtin_offsetof(gentity_t, nextFree) == 0x350, "gentity_t.nextFree");
#else
static_assert(sizeof(gentity_t) == 0x31C, "gentity_t");
static_assert(__builtin_offsetof(gentity_t, eventTime) == 0x18C, "gentity_t.eventTime");
static_assert(__builtin_offsetof(gentity_t, nextFree) == 0x30C, "gentity_t.nextFree");
#endif

struct gclient_t
{
	playerState_s ps;
#ifdef T6_STORE
	unsigned char unknown2A08[0x5414 - sizeof(playerState_s)];
	int forceSpectatorClient;    // sess
	unsigned char unknown5418[0x5428 - 0x5418];
	int connected;
	usercmd_s cmd;               // sess.cmd: the last command
	unsigned char unknown5468[0x54AC - 0x5468];
	char newnetname[32];
	unsigned char unknown54CC[0x54E0 - 0x54CC];
	float moveSpeedScaleMultiplier;
	unsigned char unknown54E4[0x54E8 - 0x54E4];
	int noSpectate;              // sess
	unsigned char unknown54EC[0x54F4 - 0x54EC];
	int team;                    // sess.cs.team
	unsigned char unknown54F8[0x5534 - 0x54F8];
	char name[32];               // sess.cs.name
	unsigned char unknown5554[0x5558 - 0x5554];
	int rank;                    // sess.cs.rank
	unsigned char unknown555C[0x5680 - 0x555C];
	int spectatorClient;
	int flags;
	unsigned char unknown5688[0x568C - 0x5688];
	bitarray<64> button_bits;
	bitarray<64> oldbutton_bits;
	bitarray<64> latched_button_bits;
	bitarray<64> button_bitsSinceLastFrame;
	unsigned char unknown56AC[0x56B4 - 0x56AC];
	int damage_blood;
	vec3_t damage_from;
	unsigned char unknown56C4[0x56FB - 0x56C4];
	bool link_useBaseAnglesForViewClamp;
	float linkAnglesFrac;
	unsigned char unknown5700[0x57F8 - 0x5700];
#else
	unsigned char unknown2A08[0x5808 - 0x2A08];
#endif
};
#ifdef T6_STORE
static_assert(sizeof(gclient_t) == 0x57F8, "gclient_t");
static_assert(__builtin_offsetof(gclient_t, newnetname) == 0x54AC, "gclient_t.sess.newnetname");
static_assert(__builtin_offsetof(gclient_t, rank) == 0x5558, "gclient_t.sess.cs.rank");
static_assert(__builtin_offsetof(gclient_t, damage_blood) == 0x56B4, "gclient_t.damage_blood");
static_assert(__builtin_offsetof(gclient_t, linkAnglesFrac) == 0x56FC, "gclient_t.linkAnglesFrac");
// SpectatorThink 140259DB0
static_assert(__builtin_offsetof(gclient_t, cmd) == 0x542C, "gclient_t.sess.cmd");
static_assert(__builtin_offsetof(gclient_t, noSpectate) == 0x54E8, "gclient_t.sess.noSpectate");
static_assert(__builtin_offsetof(gclient_t, button_bits) == 0x568C, "gclient_t.button_bits");
static_assert(__builtin_offsetof(gclient_t, button_bitsSinceLastFrame) == 0x56A4, "gclient_t.button_bitsSinceLastFrame");
#else
static_assert(sizeof(gclient_t) == 0x5808, "gclient_t");
#endif

struct actor_t
{
#ifdef T6_STORE
	unsigned char unknown0[0x58];
	struct
	{
		int eTransition;             // ai_state_transition_t: 3 leaves the state (AIS_TRANSITION_POP)
		int eState;
	} transitions[13];               // state (ActorState)
	unsigned int transitionCount;
	int eSimulatedState[6];          // ai_state_t: 9 plays a scripted animation (AIS_SCRIPTEDANIM)
	unsigned int simulatedStateLevel;
	unsigned char unknownE0[0x1E3C - 0xE0];
	struct
	{
		vec3_t vMins;
		vec3_t vMaxs;
	} Physics;
	unsigned char unknown1E54[0x3300 - 0x1E54];
#else
	unsigned char unknown0[0x2720];
#endif
};

#ifdef T6_STORE
static_assert(sizeof(actor_t) == 0x3300, "actor_t");
static_assert(__builtin_offsetof(actor_t, Physics.vMins) == 0x1E3C, "actor_t.Physics.vMins");
static_assert(__builtin_offsetof(actor_t, simulatedStateLevel) == 0xDC, "actor_t.state.simulatedStateLevel");
#endif

struct bot_t
{
	unsigned char unknown0[0x508];
	unsigned int weapon;
	unsigned char unknown50C[0x540 - 0x50C];
};
static_assert(sizeof(bot_t) == 0x540, "bot_t");

// The last bone matrix a script asked for
struct cached_tag_mat_t
{
	int time;
	int entnum;
	unsigned short name;
	vec3_t tagMat[4];  // axis, then origin
};
static_assert(sizeof(cached_tag_mat_t) == 0x3C, "cached_tag_mat_t");

// An effect that blocks sight (Scr_FXBlockSight)
struct sv_FxVisBlock_t
{
	const gentity_t *fxEnt;
	float radius;
};

struct level_locals_t
{
	gclient_t *clients;
	gentity_t *gentities;
	int gentitySize;
	int num_entities;
	gentity_t *firstFreeEnt;
	gentity_t *lastFreeEnt;
#ifdef T6_STORE
	unsigned char unknown28[0x50 - 0x28];
	actor_t *actors;
	unsigned char unknown58[0x60 - 0x58];
	bot_t *bots;
	unsigned char unknown68[0x78 - 0x68];
	int initializing;
	unsigned char unknown7C[0x80 - 0x7C];
	int maxclients;
	unsigned char unknown84[0xCC - 0x84];
	objective_t objectives[32];
	unsigned char unknown6CC[0x7D0 - 0x6CC];
	int time;
	unsigned char unknown7D4[0x1470 - 0x7D4];
	int savepersist;
	unsigned char unknown1474[0x1484 - 0x1474];
	int currentEntityThink;
	unsigned char unknown1488[0x1494 - 0x1488];
	cached_tag_mat_t cachedTagMat;
	unsigned char unknown14D0[0x2D48 - 0x14D0];
	int scriptPrintChannel;
	vec2_t compassMapUpperLeft;
	vec2_t compassMapWorldSize;
	unsigned char unknown2D5C[0x2D64 - 0x2D5C];
	int finished;                // 1: exitLevel was called, 2: map_restart (GScr_MapRestart)
	int manualNameChange;
	unsigned char unknown2D6C[0x31BC - 0x2D6C];
	int bUpdateScoresForIntermission;
	unsigned char unknown31C0[0x3280 - 0x31C0];
	int teamScores[10];
	unsigned char unknown32A8[0x3B40 - 0x32A8];
	sv_FxVisBlock_t fxVisibilityEnts[32];
#else
	unsigned char unknown18[0x2C - 0x18];
	actor_t *actors;
	unsigned char unknown30[0x798 - 0x30];
	int time;
#endif
};
#ifdef T6_STORE
static_assert(__builtin_offsetof(level_locals_t, num_entities) == 0x14, "level_locals_t.num_entities");
static_assert(__builtin_offsetof(level_locals_t, lastFreeEnt) == 0x20, "level_locals_t.lastFreeEnt");
static_assert(__builtin_offsetof(level_locals_t, actors) == 0x50, "level_locals_t.actors");
static_assert(__builtin_offsetof(level_locals_t, time) == 0x7D0, "level_locals_t.time");
#else
static_assert(__builtin_offsetof(level_locals_t, num_entities) == 0xC, "level_locals_t.num_entities");
static_assert(__builtin_offsetof(level_locals_t, lastFreeEnt) == 0x14, "level_locals_t.lastFreeEnt");
static_assert(__builtin_offsetof(level_locals_t, actors) == 0x2C, "level_locals_t.actors");
static_assert(__builtin_offsetof(level_locals_t, time) == 0x798, "level_locals_t.time");
#endif

#ifdef T6_STORE
static_assert(__builtin_offsetof(level_locals_t, initializing) == 0x78, "level_locals_t.initializing");
static_assert(__builtin_offsetof(level_locals_t, cachedTagMat) == 0x1494, "level_locals_t.cachedTagMat");
static_assert(__builtin_offsetof(level_locals_t, manualNameChange) == 0x2D68, "level_locals_t.manualNameChange");
static_assert(__builtin_offsetof(level_locals_t, fxVisibilityEnts) == 0x3B40, "level_locals_t.fxVisibilityEnts");
static_assert(__builtin_offsetof(level_locals_t, teamScores) == 0x3280, "level_locals_t.teamScores");
#endif
extern level_locals_t level;  // g_main_mp.cpp
extern gentity_t g_entities[MAX_GENTITIES];

void G_InitGentity(gentity_t *e);
void G_PrintEntities();
gentity_t *G_Spawn();
