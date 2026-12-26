// game/pathnode.cpp, Store build: the nodes AI finds its way by, and the links between them.
#pragma once
#ifdef T6_STORE
#include "game/enthandle_store.h"
#include "game_mp/g_local_mp.h"

struct pathlink_s
{
	float fDist;
	unsigned short nodeNum;
	unsigned char disconnectCount;
	unsigned char negotiationLink;
	unsigned char flags;
	unsigned char ubBadPlaceCount[5];
};
static_assert(sizeof(pathlink_s) == 0x10, "pathlink_s");

struct pathnode_t
{
	int type;  // constant: nodeType
	int spawnflags;
	unsigned short targetname;
	unsigned short script_linkName;
	unsigned short script_noteworthy;
	unsigned short target;
	unsigned short animscript;
	unsigned long long animscriptfunc;
	vec3_t vOrigin;
	float fAngle;
	vec2_t forward;
	float fRadius;
	float minUseDistSq;
	short wOverlapNode[2];
	unsigned short totalLinkCount;
	pathlink_s *Links;
	SentientHandle pOwner;  // dynamic
	int iFreeTime;
	int iValidTime[3];
	int dangerousNodeTime;  // four bits a team: how often it was marked dangerous
	int unknown68[2];
	int inPlayerLOSTime;
	short wLinkCount;
	short wOverlapCount;
	short turretEntNumber;
	short userCount;
	bool hasBadPlaceLink;
	unsigned char unknown80[0xB0 - 0x80];  // transient
};
static_assert(sizeof(pathnode_t) == 0xB0, "pathnode_t");
static_assert(__builtin_offsetof(pathnode_t, vOrigin) == 0x20, "pathnode_t.constant.vOrigin");
static_assert(__builtin_offsetof(pathnode_t, Links) == 0x48, "pathnode_t.constant.Links");
static_assert(__builtin_offsetof(pathnode_t, dangerousNodeTime) == 0x64, "pathnode_t.dynamic.dangerousNodeTime");
static_assert(__builtin_offsetof(pathnode_t, wLinkCount) == 0x74, "pathnode_t.dynamic.wLinkCount");
static_assert(__builtin_offsetof(pathnode_t, turretEntNumber) == 0x78, "pathnode_t.dynamic.turretEntNumber");

struct GameWorldPath
{
	const char *name;
	unsigned int nodeCount;
	pathnode_t *nodes;
};
extern GameWorldPath *gameWorldCurrent;

// A link a brush model that moves has taken out, in a list of its entity's; the first entry heads the free ones
struct PathLinkInfo
{
	unsigned short from;
	unsigned short to;
	unsigned short prev;
	unsigned short next;
};

struct PathGlobals  // name made up: g_path's type
{
	PathLinkInfo pathLinkInfoArray[2560];
	int pathLinkInfoArrayInited;
	unsigned int actualNodeCount;
	// extraNodes ..: not read yet
};
extern PathGlobals g_path;

enum nodeType
{
	NODE_BADNODE = 0,
	NODE_PATHNODE = 1,
	NODE_TURRET = 0x13,
};
enum
{
	// pathnode_t.spawnflags; descriptive, from the functions that test them
	PNF_PRIORITY = 0x40,
	PNF_LINKS_FIXED = 0x100,
	PNF_DISABLED = 0x200,
	PNF_DYNAMIC = 0x4000,
};

pathnode_t *Scr_GetPathnode(scriptInstance_t inst, unsigned int index);
#endif
