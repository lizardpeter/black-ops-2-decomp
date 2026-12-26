// cgame/cg_local.h: the cgame's shared state, as far as reconstructed code reads it.
#pragma once

#include "qcommon/qcommon.h"
#include "t6_assert.h"
#include "universal/q_shared.h"
#include "game_mp/g_local_mp.h"
#ifdef T6_STORE_ZM
#include "bgame/bg_animation_store.h"
#endif

struct AnimStateDef;
struct XAnimTree_s;
struct cgVehicle_t;
struct FxEffectDef;
struct XModel;

struct Material;
struct cLinkInfo_s;  // an entity's link to another, 0x48 bytes on the script's heap
#ifdef T6_STORE
// What the client keeps of a vehicle (cgVehicle_t): the parts reconstructed code uses
struct cgVehicle_t
{
	int lastGunnerFire[4];
	int wheelSurfType[6];  // surfaces, 0 for a wheel in the air
	// fireTime ..: not read yet
};
#endif

// A client entity (0x380 bytes on the server, 0x3D8 on the Store). Only the fields reconstructed code reads, with
// nextState's flattened to their offsets in the entity; the Store's nextState is 0x18 bytes further on.
struct centity_t
{
#ifdef T6_STORE
	unsigned char unknown0[0x2];
	unsigned char poseEType;           // pose.eType
	unsigned char poseETypeUnion;      // pose.eTypeUnion
	unsigned char poseLocalClientNum;  // pose.localClientNum
	unsigned char unknown5[0x40 - 0x5];
	vec3_t poseOrigin;  // pose.origin, pose.angles
	vec3_t poseAngles;
	unsigned char unknown58[0x80 - 0x58];
	int poseTriggerTime;  // pose.fx.triggerTime, which a trigger keeps flags in
	unsigned char unknown84[0x178 - 0x84];
	LerpEntityState prevState;
	union
	{
		entityState_s nextState;
		struct
		{
			unsigned char unknown1F4[0x6A];
			unsigned short actorAiType;  // nextState.lerp.u.actor.aiType
			unsigned char unknown260[0x266 - 0x260];
			unsigned short scriptMoverAiType;  // nextState.lerp.u.scriptMover.aiType (by the server's spacing; unverified)
			unsigned char unknown268[0x2CC - 0x268];
			short eType;  // nextState.eType
		};
	};
	short previousEventSequence;
	int miscTime;
	int lastMuzzleFlash;
	int numShotsFiredLast;
	unsigned short attachModelNames[2];  // indices of cgs_t.gameModels
	unsigned short attachTagNames[2];    // script strings
	XAnimTree_s *tree;
	void *destructible;
	NitrousVehicle *nitrousVeh;
	cLinkInfo_s *linkInfo;
	cgVehicle_t *vehicle;
	unsigned char unknown330[0x368 - 0x330];  // clientTagCache ..
	Material *compassMaterial;                // 0x368
	unsigned char unknown370[0x3BC - 0x370];  // lastTrailTime ..
	unsigned int stepSound;                   // an alias' id
	unsigned char footstepSurfaceOverride;
	unsigned char unknown3C1[0x3CC - 0x3C1];  // deployedRiotshieldHits
	unsigned int packed_bits[2];  // bit 1: nextValid
	unsigned char unknown3D4[0x3D8 - 0x3D4];
#else
	unsigned char unknown0[0x1DC];
	unsigned char nextState[0x6A];  // entityState_s, read only through the fields below
	unsigned short actorAiType;     // nextState.lerp.u.actor.aiType
	unsigned char unknown248[0x24E - 0x248];
	unsigned short scriptMoverAiType;  // nextState.lerp.u.scriptMover.aiType
	unsigned char unknown250[0x2B4 - 0x250];
	short eType;  // nextState.eType
	unsigned char unknown2B6[0x378 - 0x2B6];
	unsigned int packed_bits[2];  // bit 1: nextValid
#endif
};
#ifdef T6_STORE
// t6mp_msstore: CL_CreateCmd 140194E20 (Demo_ClampViewAngleForLockedOnEntity and CG_GetEntity inlined)
static_assert(sizeof(centity_t) == 0x3D8, "centity_t (Store)");
static_assert(__builtin_offsetof(centity_t, poseOrigin) == 0x40, "centity_t.pose.origin (Store)");  // RestoreMovers 1406F5265
static_assert(__builtin_offsetof(centity_t, eType) == 0x2CC, "centity_t.eType (Store)");
static_assert(__builtin_offsetof(centity_t, packed_bits) == 0x3CC, "centity_t.packed_bits (Store)");
static_assert(__builtin_offsetof(centity_t, poseTriggerTime) == 0x80 && __builtin_offsetof(centity_t, stepSound) == 0x3BC, "centity_t (Store: 140146A50, 1401465D0)");
static_assert(__builtin_offsetof(centity_t, compassMaterial) == 0x368, "centity_t.compassMaterial (Store)");  // 1401428D0
static_assert(__builtin_offsetof(centity_t, nextState) == 0x1F4, "centity_t.nextState (Store)");
static_assert(__builtin_offsetof(centity_t, attachModelNames) == 0x2FC, "centity_t.attachModelNames (Store)");  // CScr_Attach 14013C190
static_assert(__builtin_offsetof(centity_t, tree) == 0x308, "centity_t.tree (Store)");              // CScr_UseAnimTree 140140180
static_assert(__builtin_offsetof(centity_t, nitrousVeh) == 0x318, "centity_t.nitrousVeh (Store)");  // CScrCmd_GetThrottle 140134D30
static_assert(__builtin_offsetof(centity_t, linkInfo) == 0x320, "centity_t.linkInfo (Store)");      // CScrCmd_Unlink 140143050
static_assert(__builtin_offsetof(centity_t, vehicle) == 0x328, "centity_t.vehicle (Store)");        // CScrCmd_GetWheelSurface 140135C10
#else
static_assert(sizeof(centity_t) == 0x380, "centity_t");
static_assert(__builtin_offsetof(centity_t, actorAiType) == 0x246, "centity_t.nextState.lerp.u.actor.aiType");
static_assert(__builtin_offsetof(centity_t, eType) == 0x2B4, "centity_t.nextState.eType");
#endif

#define MAX_LOCAL_CENTITIES ((1<<10) + 768)

extern centity_t *cg_entitiesArray[1];  // cg_main.cpp: per local client, allocated when the cgame starts

// AI types' theater lock-on limits (0x1C bytes)
struct AIDemoLockOnView
{
	int heightOffset;
	float pitchMin;
	float pitchMax;
};

struct AIDemoLockOnValues
{
	float highlightDistance;
	AIDemoLockOnView views[2];
};

// An AI type's script data (0x44 bytes on the server); only demoLockOn is read. The Store's has it at +0x48.
struct AITypeScript
{
#ifdef T6_STORE
	unsigned __int64 main;       // the scripts' functions
	unsigned __int64 precache;
	unsigned __int64 spawner;
	unsigned char aiTypeIndex;
	unsigned char clientAiTypeIndex;
	unsigned __int64 clientMain;
	unsigned __int64 clientPrecache;
	void *footstepTable;
	void *footstepFXTable;
	AnimStateDef *animStateDef;
#else
	int main;
	int precache;
	int spawner;
	unsigned char aiTypeIndex;
	unsigned char clientAiTypeIndex;
	int clientMain;
	int clientPrecache;
	void *footstepTable;
	void *footstepFXTable;
	AnimStateDef *animStateDef;
#endif
	AIDemoLockOnValues demoLockOn;
#ifdef T6_STORE
	bool bAITypeGeneratesFootstepCallback;
	bool bClientPrecacheCalled;
#endif
};
#ifdef T6_STORE
static_assert(sizeof(AITypeScript) == 0x68 && __builtin_offsetof(AITypeScript, demoLockOn) == 0x48, "AITypeScript (Store)");
static_assert(__builtin_offsetof(AITypeScript, clientPrecache) == 0x28 && __builtin_offsetof(AITypeScript, bClientPrecacheCalled) == 0x65,
              "AITypeScript (Store: CScr_BuildClientsideAITypeList 140147070)");
#else
static_assert(__builtin_offsetof(AITypeScript, demoLockOn) == 0x24, "AITypeScript.demoLockOn");
#endif

// The entity strings' key and value pairs as they are read (SpawnVar)
struct SpawnVar
{
	bool spawnVarsValid;
	int numSpawnVars;
	char *spawnVars[64][2];
	int numSpawnVarChars;
	char spawnVarChars[2048];
};
#ifdef T6_STORE
static_assert(sizeof(SpawnVar) == 0xC10, "SpawnVar (Store)");
struct FootstepTableDef;
struct FootstepFXTableDef;
#endif

// The cgame's level state
struct cg_level_locals_t
{
#ifdef T6_STORE
	int scriptPrintChannel;
	SpawnVar spawnVar;
	unsigned char unknownC18[0x4028 - 0xC18];  // triggerIndex .. entTriggerIndex
	AITypeScript *aiTypes[255];
	void *zbarrierTypes[255];                  // ZBarrierType
	FootstepTableDef *player1stPerson;
	FootstepTableDef *player3rdPerson;
	FootstepTableDef *player1stPersonQuiet;
	FootstepTableDef *player3rdPersonQuiet;
	FootstepTableDef *player3rdPersonLoud;
	FootstepTableDef *defaultAi;
	FootstepTableDef *dogSteps;
	FootstepFXTableDef *defaultFootstepFX;
	vec2_t mapLatLong;
	vec2_t mapLatLongOrigin;
#else
	unsigned char unknown0[0x3E1C];
	AITypeScript *aiTypes[255];
#endif
};
#ifdef T6_STORE
static_assert(sizeof(cg_level_locals_t) == 0x5068, "cg_level_locals_t (the server PDB's, x64)");
static_assert(__builtin_offsetof(cg_level_locals_t, aiTypes) == 0x4028, "cg_level_locals_t.aiTypes (Store)");  // CL_CreateCmd 140194E20
static_assert(__builtin_offsetof(cg_level_locals_t, player1stPerson) == 0x5018, "cg_level_locals_t.player1stPerson (Store)");  // 140147270
#endif

extern cg_level_locals_t cg_level;  // cg_main.cpp

// 00404450  cgame/cg_local.h:281 (inlined in the Store build). The dedicated server has no client entities: its
// build always calls Com_Error here (Com_IsDedicatedServer).
inline centity_t *CG_GetEntity(LocalClientNum_t localClientNum, int entityIndex)
{
	bcassert_in("c:\\t6\\code\\src\\cgame\\../cgame/cg_local.h", 282, localClientNum, MAX_LOCAL_CLIENTS);
	bcassert_in("c:\\t6\\code\\src\\cgame\\../cgame/cg_local.h", 283, entityIndex, MAX_LOCAL_CENTITIES);
	if (Com_IsDedicatedServer())
		Com_Error(ERR_DROP, "You can't call this on the dedicated server, there is no local client!\n");
	return &cg_entitiesArray[localClientNum][entityIndex];
}

// The cgame's static state (cgs_t, 0x5C60 bytes on the server): only the fields reconstructed code reads.
struct cgs_t
{
	int viewX;
	int viewY;
	int viewWidth;
	int viewHeight;
	float viewAspect;
#ifdef T6_STORE
	unsigned char unknown14[0x28 - 0x14];
	int processedSnapshotNum;  // Demo_UpdateCurrentSnapshot 1405EF067
	unsigned char unknown2C[0x2D0 - 0x2C];
	XModel *gameModels[512];
	const FxEffectDef *fxs[196];
	unsigned char unknown18F0[0x1C54 - 0x18F0];
	// name made up (Store only, no server field here): Com_Frame_Try_Block_Function caps com_maxfps to it when it is
	// positive (the server's sv_clientFpsLimit, as the client has it)
	int clientFpsLimit;
#ifdef T6_STORE_ZM
	unsigned char unknown1C58[0x4120 - 0x1C58];
	actorInfo_t actorCorpseInfo[8];
#endif
#endif
};
#ifdef T6_STORE
static_assert(__builtin_offsetof(cgs_t, processedSnapshotNum) == 0x28, "cgs_t.processedSnapshotNum (Store)");
static_assert(__builtin_offsetof(cgs_t, clientFpsLimit) == 0x1C54, "cgs_t (Store)");
static_assert(__builtin_offsetof(cgs_t, gameModels) == 0x2D0, "cgs_t.gameModels (Store)");  // CScr_Attach 14013C190
static_assert(__builtin_offsetof(cgs_t, fxs) == 0x12D0, "cgs_t.fxs (Store)");                // CScr_PlayFXOnTag 140149C80
#endif
#ifdef T6_STORE_ZM
static_assert(__builtin_offsetof(cgs_t, actorCorpseInfo[0].animInfo.lerp.animationState) == 0x44CC, "cgs_t (ZM)");
#endif
extern cgs_t *cgsArray;  // cg_main.cpp

struct Material;

// The cgame's media (cgMedia_t, 0x16D4 bytes on the MP server; the PDB's other variant is 0x16D0): only the fields
// reconstructed code reads. The Store's layout isn't located yet.
struct Font_s;
struct cgMedia_t
{
	unsigned char unknown0[0x4A0];
	Font_s *smallDevFont;  // CG_DrawChangelistMismatch's (registered there on first use)
	unsigned char unknown4A4[0x16A4 - 0x4A4];
	Material *textDecodeCharacters;      // the typewriter pulse's scrambled letters
	Material *textDecodeCharactersGlow;  // and their glow
	unsigned char unknown16AC[0x16D4 - 0x16AC];
};
#ifndef T6_STORE
static_assert(sizeof(cgMedia_t) == 0x16D4, "cgMedia_t");
static_assert(__builtin_offsetof(cgMedia_t, smallDevFont) == 0x4A0, "cgMedia_t");
#endif
extern cgMedia_t cgMedia;  // cg_main.cpp
