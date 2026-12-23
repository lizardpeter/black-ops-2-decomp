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
			unsigned char unknown50[0x5C - 0x50];
			int ownerNum;
		} missile;
		struct
		{
			unsigned char unknown50[0x66 - 0x50];
			unsigned short aiType;
		} actor;
		struct
		{
			unsigned char unknown50[0x6E - 0x50];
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
	unsigned char unknown80[0x90 - 0x80];  // staticState ..
	union
	{
		unsigned char hardlineTeam;        // un2.hardline.team; a script mover's killcam field of view
		short animState;                   // un2.animState.state: a player's vehicle's flags
		struct
		{
			int legsAnim;
			int torsoAnim;
		} anim;                            // un2.anim
	};
	unsigned char unknown98[0xB8 - 0x98];
	clientLinkInfo_t clientLinkInfo;
	unsigned char unknownBC[0xD8 - 0xBC];
	short eType;  // MSG_ReadDeltaEntity (Store 1403B0CA5) writes it and picks the entity's field list by it
	unsigned char unknownDA[0xF8 - 0xDA];
};
static_assert(sizeof(entityState_s) == 0xF8, "entityState_s");
static_assert(__builtin_offsetof(entityState_s, eType) == 0xD8, "entityState_s.eType");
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
	unsigned char unknown100[0x118 - 0x100];
	int contents;  // entityShared_t: contents .. currentAngles
	unsigned char unknown11C[0x134 - 0x11C];
	vec3_t currentOrigin;
	vec3_t currentAngles;
	unsigned char unknown14C[0x158 - 0x14C];
	gclient_t *client;
	actor_t *actor;
	sentient_t *sentient;
	void *pTurretInfo;
	void *destructible;
	vehicle_t *vehicle;
	unsigned short model;
	unsigned char unknown18A[0x18E - 0x18A];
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
	unsigned char unknown1AC[0x1B8 - 0x1AC];
	int processedFrame;          // the level.framenum it last ran in (G_RunFrameForEntity)
	unsigned char unknown1BC[0x1C0 - 0x1BC];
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
			unsigned char unknown0[0x11];
			bool requireLookAt;
		} trigger;
		struct
		{
			unsigned char unknown0[0x1C];
			int team;
		} missile;
		unsigned char unknown258[0x2D0 - 0x258];
	};
	void *tagInfo;
	unsigned char unknown2D8[0x350 - 0x2D8];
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
static_assert(__builtin_offsetof(gentity_t, classname) == 0x192, "gentity_t.classname");
static_assert(__builtin_offsetof(gentity_t, eventTime) == 0x1A8, "gentity_t.eventTime");
static_assert(__builtin_offsetof(gentity_t, actor) == 0x160, "gentity_t.actor");
static_assert(__builtin_offsetof(gentity_t, processedFrame) == 0x1B8, "gentity_t.processedFrame");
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
	unsigned char unknown5468[0x54E0 - 0x5468];
	float moveSpeedScaleMultiplier;
	unsigned char unknown54E4[0x54E8 - 0x54E4];
	int noSpectate;              // sess
	unsigned char unknown54EC[0x54F4 - 0x54EC];
	int team;                    // sess.cs.team
	unsigned char unknown54F8[0x5680 - 0x54F8];
	int spectatorClient;
	int flags;
	unsigned char unknown5688[0x568C - 0x5688];
	bitarray<64> button_bits;
	bitarray<64> oldbutton_bits;
	bitarray<64> latched_button_bits;
	bitarray<64> button_bitsSinceLastFrame;
	unsigned char unknown56AC[0x56FC - 0x56AC];
	float linkAnglesFrac;
	unsigned char unknown5700[0x57F8 - 0x5700];
#else
	unsigned char unknown2A08[0x5808 - 0x2A08];
#endif
};
#ifdef T6_STORE
static_assert(sizeof(gclient_t) == 0x57F8, "gclient_t");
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
	unsigned char unknown0[0x3300];
#else
	unsigned char unknown0[0x2720];
#endif
};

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
	unsigned char unknown7C[0x7CC - 0x7C];
	int framenum;
	int time;
	int previousTime;
	int frametime;
	unsigned char unknown7DC[0x1470 - 0x7DC];
	int savepersist;
	unsigned char unknown1474[0x1484 - 0x1474];
	int currentEntityThink;      // the entity number G_RunFrame is at, -1 outside its loop
	unsigned char unknown1488[0x1494 - 0x1488];
	cached_tag_mat_t cachedTagMat;
	unsigned char unknown14D0[0x2D64 - 0x14D0];
	int finished;                // 1: exitLevel was called, 2: map_restart (GScr_MapRestart)
	int manualNameChange;
	unsigned char unknown2D6C[0x31BC - 0x2D6C];
	int bUpdateScoresForIntermission;
	unsigned char unknown31C0[0x3280 - 0x31C0];
	int teamScores[10];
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
static_assert(__builtin_offsetof(level_locals_t, teamScores) == 0x3280, "level_locals_t.teamScores");
#endif
extern level_locals_t level;  // g_main_mp.cpp
extern gentity_t g_entities[MAX_GENTITIES];

void G_InitGentity(gentity_t *e);
void G_PrintEntities();
gentity_t *G_Spawn();
