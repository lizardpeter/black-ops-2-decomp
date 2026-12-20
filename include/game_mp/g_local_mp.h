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
	unsigned char unknown1[0xC - 0x1];  // trTime, trDuration
	vec3_t trBase;
	unsigned char unknown18[0x24 - 0x18];  // trDelta
};
static_assert(sizeof(trajectory_t) == 0x24, "trajectory_t");

struct LerpEntityState
{
	int eFlags;
	int eFlags2;
	trajectory_t pos;
	trajectory_t apos;
	unsigned char unknown50[0x7C - 0x50];  // u, useCount, faction, clientFields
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
	unsigned char unknown80[0xB8 - 0x80];  // staticState ..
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

struct gentity_t
{
	entityState_s s;
	entityShared_t r;
#ifdef T6_STORE
	unsigned char unknown100[0x1A8 - 0xF8 - sizeof(entityShared_t)];
	int eventTime;
	unsigned char unknown1AC[0x350 - 0x1AC];
	gentity_t *nextFree;
	unsigned char unknown358[0x368 - 0x358];
#else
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
static_assert(__builtin_offsetof(gentity_t, eventTime) == 0x1A8, "gentity_t.eventTime");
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
	unsigned char unknown2A08[0x57F8 - 0x2A08];
#else
	unsigned char unknown2A08[0x5808 - 0x2A08];
#endif
};
#ifdef T6_STORE
static_assert(sizeof(gclient_t) == 0x57F8, "gclient_t");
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
	unsigned char unknown58[0x7D0 - 0x58];
	int time;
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

extern level_locals_t level;  // g_main_mp.cpp

void G_InitGentity(gentity_t *e);
void G_PrintEntities();
gentity_t *G_Spawn();
