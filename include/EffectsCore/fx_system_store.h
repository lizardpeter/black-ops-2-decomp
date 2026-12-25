// EffectsCore/fx_system.h, Store build: the effects being played, from the server's PDB laid out for x64
#pragma once
#ifdef T6_STORE
#include "game_mp/g_local_mp.h"
#include "qcommon/qcommon.h"
#include "universal/q_shared.h"

struct FxEffectDef;
struct orientation_t;

enum
{
	FX_NO_DOBJ = 0x7FF,
	FX_NO_BONE = 0x1FF,
	// FxEffect.status (CoD4's names)
	FX_STATUS_REF_COUNT_MASK = 0x3FFF,
	FX_STATUS_BASE_REF_RELEASED = 0x8000,  // descriptive
	FX_STATUS_HAS_PENDING_LOOP_ELEMS = 0x10000,
	FX_STATUS_LOCK = 0x20000000,
};

struct FxEffect
{
	unsigned char unknown0[0xA0];  // boneOffset .. effectToGroundEntAtSpawn
	const FxEffectDef *def;
	unsigned char unknownA8[0xB4 - 0xA8];  // firstElemHandle ..
	unsigned int ownerEffect;
	unsigned char unknownB8[0xD8 - 0xB8];  // boltAndSortOrder ..
	unsigned int uniqueHandle;
	unsigned char unknownDC[0x100 - 0xDC];  // occlusionVisibility ..
	volatile long status;   // of its container (FxEffectContainer::atomics): references, flags and lock
	volatile long status2;  // bit 0 set by FX_ThroughWithEffect, bit 2 tested by FX_StopEffect
};
static_assert(__builtin_offsetof(FxEffect, uniqueHandle) == 0xD8 && __builtin_offsetof(FxEffect, status) == 0x100, "FxEffect (x64)");

struct FxUniqueHandleNode  // FxUniqueHandleDb::Node
{
	int nextNode;
	unsigned int handle;
	unsigned short effect;  // in 16 bytes from the effects' start; 0xFFFF for none
	unsigned short pad[3];
};
struct FxUniqueHandleDb
{
	FxUniqueHandleNode nodes[1024];  // by the handle's upper half less one
	int firstFreeNode;
	int numNodesInUse;
	int pad[2];
};

struct FxSystem
{
	unsigned char unknown0[0x2B0];  // camera ..
	FxEffect *effects;              // FxEffectContainer
	unsigned char unknown2B8[0x304 - 0x2B8];  // elems ..
	bool isInitialized;
	bool isArchiving;
	unsigned char localClientNum;
	unsigned int restartList[32];
	FxUniqueHandleDb *uniqueHandleDb;
	unsigned char unknown390[0x3B0 - 0x390];  // actions ..
	void *shared;                             // FxSystemShared
	unsigned char unknown3B8[0x3C0 - 0x3B8];
};
static_assert(sizeof(FxSystem) == 0x3C0 && __builtin_offsetof(FxSystem, uniqueHandleDb) == 0x388 && __builtin_offsetof(FxSystem, shared) == 0x3B0,
              "FxSystem (x64)");
extern FxSystem *fx_systemPool;  // one here
extern const orientation_t orIdentity;

unsigned int FX_SpawnEffect(const FxSystem *system, const FxEffectDef *remoteDef, int msecBegin, const vec3_t &origin, const vec3_t *const axis,
                            int dobjHandle, int boneIndex, int runnerSortOrder, unsigned int owner, unsigned int markEntnum,
                            const orientation_t *boneOffset, bool markViewmodel, unsigned int randomSeed, int lightingOriginOffset,
                            float primaryLightFraction, int flags);
void FX_EffectRemoveBaseRefByHandle(const FxSystem *system, unsigned int handle);
unsigned int FX_SpawnBoltedEffect(LocalClientNum_t localClientNum, const FxEffectDef *remoteDef, int startMsec, int dobjHandle, int boneIndex);
unsigned int FX_PlayOrientedEffect(LocalClientNum_t localClientNum, const FxEffectDef *def, int startMsec, const vec3_t &origin, const vec3_t *const axis);
void FX_ThroughWithEffect(const FxSystem *system, FxEffect *effect, bool forcekill);

// EffectsCore/fx_unique_handle.cpp's UniqueHandleToEffect (inlined): null for one that is over
inline FxEffect *UniqueHandleToEffect(const FxSystem *system, unsigned int handle)
{
	if (!handle || !system->uniqueHandleDb)
		return nullptr;
	const FxUniqueHandleNode &node = system->uniqueHandleDb->nodes[(handle >> 16) - 1];
	if (node.handle != handle || node.effect == 0xFFFF)
		return nullptr;
	FxEffect *effect = reinterpret_cast<FxEffect *>(reinterpret_cast<unsigned char *>(system->effects) + 16 * node.effect);
	return effect->uniqueHandle == handle ? effect : nullptr;
}

// name made up: FX_ThroughWithEffect of a local client and a handle (inlined)
inline void FX_ThroughWithEffectHandle(const FxSystem *system, unsigned int handle, bool forcekill)
{
	if (!system->isInitialized)
		return;
	if (FxEffect *effect = UniqueHandleToEffect(system, handle))
		FX_ThroughWithEffect(system, effect, forcekill);
}
#endif
