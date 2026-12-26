// bgame/bg_animation.h: the players' animations (mp/playeranim.script), Store x64 layout; only the fields
// reconstructed code uses.
#pragma once
#include "bgame/bg_pmove_store.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"

struct XAnimTree_s;
struct entityState_s;

struct scr_anim_s
{
	union
	{
		const unsigned char *linkPointer;
		struct
		{
			unsigned short index;
			unsigned short tree;
		};
	};
};

struct animation_s
{
	char name[64];
	int initialLerp;
	int finalLerp;
	float forceAnimRate;
	float moveSpeed;
	float rotSpeed;
	int duration;
	int nameHash;
	int flags;
	unsigned char unknown60[0x78 - 0x60];  // movetype .. noteType
};
static_assert(sizeof(animation_s) == 0x78, "animation_s");
static_assert(__builtin_offsetof(animation_s, nameHash) == 0x58, "animation_s.nameHash");

enum
{
	// animation_s.flags; the names are descriptive: what an animation played for an event is stretched to last
	ANIMFL_FIT_WEAPON_TIME = 0x4000,
	ANIMFL_FIT_WEAPON_DELAY = 0x8000,

	ANIM_TOGGLEBIT = 0x400,  // in an animation's number: flipped to start the same one again
};

struct animScriptData_t
{
	animation_s animations[1024];
	unsigned int numAnimations;
	// scriptAnims ..: not read yet
};
static_assert(__builtin_offsetof(animScriptData_t, numAnimations) == 0x1E000, "animScriptData_t.numAnimations");

struct animScriptCommand_t
{
	short bodyPart[2];
	short animIndex[2];
	unsigned short animDuration[2];
	const void *soundAlias;
	unsigned short tagName;
	unsigned short flags;
};
static_assert(sizeof(animScriptCommand_t) == 0x20, "animScriptCommand_t (Store)");

// An animation while mp/playeranim.script is being read
struct loadAnim_t
{
	scr_anim_s anim;
	int iNameHash;
	char szAnimName[64];
};
static_assert(sizeof(loadAnim_t) == 0x50, "loadAnim_t (Store)");
static_assert(__builtin_offsetof(loadAnim_t, szAnimName) == 0xC, "loadAnim_t.szAnimName");

struct lerpFrame_t
{
	float yawAngle;
	int yawing;
	float pitchAngle;
	int pitching;
	int animationNumber;
	const animation_s *animation;
	int animationTime;
	vec3_t oldFramePos;
	float oldFrameYaw;
	float animSpeedScale;
	int oldFrameSnapshotTime;
};
static_assert(sizeof(lerpFrame_t) == 0x40, "lerpFrame_t (Store)");
static_assert(__builtin_offsetof(lerpFrame_t, animationTime) == 0x20, "lerpFrame_t.animationTime");  // 14060D26C

enum scriptAnimConditions_t
{
	ANIM_COND_MOVESTATUS = 5,
};

enum scriptAnimMoveStatus_t  // the enumerators' names are descriptive
{
	ANIM_MOVESTATUS_STATIONARY = 0,
	ANIM_MOVESTATUS_MOVING = 1,
	ANIM_MOVESTATUS_RUNNING = 2,
};

// A player as the animation code and the client see it
struct clientInfo_t
{
	int infoValid;
	unsigned char unknown4[0x2C - 0x4];
	int team;  // team_t
	unsigned char unknown30[0x70 - 0x30];
	unsigned int perks[2];
	unsigned char unknown78[0x460 - 0x78];
	lerpFrame_t legs;
	lerpFrame_t torso;
	unsigned char unknown4E0[0x4F4 - 0x4E0];
	int leftHandGun;
	int dobjDirty;
	unsigned char unknown4FC[0x57C - 0x4FC];
	unsigned int clientConditions[25];
	XAnimTree_s *pXAnimTree;
	unsigned char unknown5E8[0x614 - 0x5E8];
	int attachedVehEntNum;  // ENTITYNUM_NONE outside vehicles
	int attachedVehSeat;
	unsigned char unknown61C[0x870 - 0x61C];
};
static_assert(sizeof(clientInfo_t) == 0x870, "clientInfo_t (Store)");  // 14060F35A
static_assert(__builtin_offsetof(clientInfo_t, leftHandGun) == 0x4F4, "clientInfo_t.leftHandGun");
static_assert(__builtin_offsetof(clientInfo_t, pXAnimTree) == 0x5E0, "clientInfo_t.pXAnimTree");  // 14060D22E

#ifdef T6_STORE_ZM
// Demo_WriteCustomSnapshotInformation_Actors (ZM 1405E2430) compares a corpse with the actor it came from.
struct actorLerpFrame_t
{
	int bAnimating;
	int animationState;
};

struct animInfo_t
{
	actorLerpFrame_t lerp;
	lerpFrame_t legs;
};

struct actorInfo_t
{
	int infoValid;
	int nextValid;
	int actorNum;
	int entityNum;
	unsigned char unknown10[0x370 - 0x10];
	unsigned int modelChecksum;
	unsigned char unknown374[0x3A8 - 0x374];
	animInfo_t animInfo;
	unsigned char unknown3F0[0x500 - 0x3F0];
	XAnimTree_s *pXAnimTree;
};
static_assert(sizeof(actorInfo_t) == 0x508, "actorInfo_t (Store ZM)");
static_assert(__builtin_offsetof(actorInfo_t, actorNum) == 8, "actorInfo_t.actorNum");
static_assert(__builtin_offsetof(actorInfo_t, modelChecksum) == 0x370, "actorInfo_t.modelChecksum");
static_assert(__builtin_offsetof(actorInfo_t, animInfo.lerp.bAnimating) == 0x3A8, "actorInfo_t.bAnimating");
static_assert(__builtin_offsetof(actorInfo_t, animInfo.lerp.animationState) == 0x3AC, "actorInfo_t.animationState");
static_assert(__builtin_offsetof(actorInfo_t, pXAnimTree) == 0x500, "actorInfo_t.pXAnimTree");
#endif

// The animation state of one game: the server's, or the client's in its cg_t (+0x6B8B8)
struct clientField_s;
struct bgs_clientfieldapi_t
{
	void (*CompareHashToGameState)(unsigned int hash);
	bool (*AllowVersionReRegistration)();
	bool (*FieldVersionAllowsRegistration)(clientField_s *field, unsigned int version);
	bool (*ServerVersionAllowsRegistration)(unsigned int version);
};
struct bgsClientFields_s;
struct bgs_t
{
	animScriptData_t *animData;  // bgsAnim_s, which starts with it
	bgsClientFields_s *clientFields;
	unsigned char unknown10[0x20 - 0x10];
	int time;
	int latestSnapshotTime;
	int frametime;
	int anim_user;
	unsigned char unknown30[0xD0 - 0x30];
	clientInfo_t clientinfo[18];
#ifdef T6_STORE_ZM
	actorInfo_t actorinfo[32];
#else
	unsigned char unknown98B0[0x139B0 - 0x98B0];
#endif
	unsigned char unknown139B0[8];
	void (*Scr_AddInt)(int value);
	void (*Scr_AddFloat)(float value);
	void (*Scr_AddString)(const char *value);
	void (*Scr_AddLocalClientNumber)(int client);
	void (*Scr_ExecEntThreadNum)(int client, int entNum, unsigned long long function, int numParams);
	bgs_clientfieldapi_t clientFieldAPI;
};
static_assert(__builtin_offsetof(bgs_t, Scr_AddInt) == 0x139B8, "bgs_t.Scr_AddInt");
static_assert(__builtin_offsetof(bgs_t, Scr_ExecEntThreadNum) == 0x139D8, "bgs_t.Scr_ExecEntThreadNum");
static_assert(__builtin_offsetof(bgs_t, clientFieldAPI) == 0x139E0, "bgs_t.clientFieldAPI");
static_assert(__builtin_offsetof(bgs_t, clientFieldAPI.AllowVersionReRegistration) == 0x139E8, "version override");
static_assert(__builtin_offsetof(bgs_t, clientFieldAPI.FieldVersionAllowsRegistration) == 0x139F0, "field version");
static_assert(__builtin_offsetof(bgs_t, clientFieldAPI.ServerVersionAllowsRegistration) == 0x139F8, "server version");
static_assert(__builtin_offsetof(bgs_t, clientFields) == 0x8, "bgs_t.clientFields");  // 1400B2B28
static_assert(__builtin_offsetof(bgs_t, anim_user) == 0x2C, "bgs_t.anim_user");            // 140604814
static_assert(__builtin_offsetof(bgs_t, clientinfo) == 0xD0, "bgs_t.clientinfo (Store)");  // the client's: cg_t +0x6B988

T6_GLOBAL T6_THREAD bgs_t *bgs;  // the game this thread is working on

struct animStringItem_t
{
	const char *string;
	int hash;
};

void BG_AddVehicleName(const char *vehName, int vehType, int drivers, int gunners, int passengers);
int BG_AnimationIndexForString(const char *string);
void BG_AnimParseError(const char *msg, ...);
enum scriptAnimEventTypes_t : int;  // ANIM_ET_DEATH is 1
animScriptCommand_t *BG_AnimScriptEventGetCommand(playerState_s *ps, scriptAnimEventTypes_t event, unsigned int *holdrand);
int BG_AnimScriptEvent(pmove_t *pm, scriptAnimEventTypes_t event, int isContinue, int force, unsigned int *holdrand);
int BG_ExecuteCommand(playerState_s *ps, animScriptCommand_t *scriptCommand, int setTimer, int isContinue, int force);
void BG_PlayerAngles(LocalClientNum_t localClientNum, const entityState_s *es, clientInfo_t *ci);
void BG_RunLerpFrameRate(LocalClientNum_t localClientNum, clientInfo_t *ci, lerpFrame_t *lf, int newAnimation,
                         const entityState_s *es, vec3_t origin, vec3_t angles);
void BG_PlayerAnimation(LocalClientNum_t localClientNum, const entityState_s *es, clientInfo_t *ci, vec3_t origin,
                        vec3_t angles);
void BG_LocalEvalMoveStatus(pmove_t *pm);
