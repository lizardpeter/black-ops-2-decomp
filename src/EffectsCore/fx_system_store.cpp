// EffectsCore/fx_system.cpp, Store build: playing and stopping effects. Each comment gives the server's address and line
// and the Store MP's address.
#ifdef T6_STORE
#include "EffectsCore/fx_system_store.h"

extern "C" long _InterlockedCompareExchange(volatile long *destination, long exchange, long comparand);
extern "C" long _InterlockedExchangeAdd(volatile long *addend, long value);
extern "C" long _InterlockedOr(volatile long *destination, long value);
extern "C" __declspec(dllimport) void Sleep(unsigned long milliseconds);
#pragma intrinsic(_InterlockedCompareExchange, _InterlockedExchangeAdd, _InterlockedOr)

void FX_DelRefToEffect(const FxSystem *system, FxEffect *effect, unsigned int stackCount);
void FX_StopEffect(const FxSystem *system, FxEffect *effect);
void FX_KillEffect(const FxSystem *system, FxEffect *effect, FxEffect *remoteEffect, const FxEffectDef *remoteDef);

// EffectsCore/fx_unique_handle.cpp's UniqueHandleToEffect (inlined): null for one that is over
static inline FxEffect *UniqueHandleToEffect(const FxSystem *system, unsigned int handle)
{
	if (!handle || !system->uniqueHandleDb)
		return nullptr;
	const FxUniqueHandleNode &node = system->uniqueHandleDb->nodes[(handle >> 16) - 1];
	if (node.handle != handle || node.effect == 0xFFFF)
		return nullptr;
	FxEffect *effect = reinterpret_cast<FxEffect *>(reinterpret_cast<unsigned char *>(system->effects) + 16 * node.effect);
	return effect->uniqueHandle == handle ? effect : nullptr;
}

// 0057F5D0  EffectsCore/fx_system.h:772 (140238190): its lock is counted in the status's upper bits
void FX_AcquireEffectLock(FxEffect *effect)
{
	int tries = 0;
	long status;
	do
	{
		do
		{
			status = effect->status;
			if (++tries > 1)
				Sleep(0);
		} while (static_cast<unsigned int>(status) >= FX_STATUS_LOCK);
	} while (_InterlockedCompareExchange(&effect->status, status + FX_STATUS_LOCK, status) != status);
}
static inline void FX_ReleaseEffectLock(FxEffect *effect)
{
	_InterlockedExchangeAdd(&effect->status, -FX_STATUS_LOCK);
}

// 005984F0  EffectsCore/fx_system.cpp:1122 (inlined): the reference its player holds, let go once
static inline void FX_EffectRemoveBaseRef(const FxSystem *system, FxEffect *effect)
{
	if (!(_InterlockedOr(&effect->status, FX_STATUS_BASE_REF_RELEASED) & FX_STATUS_BASE_REF_RELEASED))
		FX_DelRefToEffect(system, effect, 0);
}

// 140248E90, name made up: FX_EffectRemoveBaseRef for an effect given by its handle, which the Store keeps out of line
void FX_EffectRemoveBaseRefByHandle(const FxSystem *system, unsigned int handle)
{
	if (FxEffect *effect = UniqueHandleToEffect(system, handle))
		FX_EffectRemoveBaseRef(system, effect);
}

// 005993B0  EffectsCore/fx_system.cpp:2196 (14024A290)
unsigned int FX_PlayOrientedEffect(LocalClientNum_t, const FxEffectDef *def, int startMsec, const vec3_t &origin, const vec3_t *const axis)
{
	const FxSystem *system = fx_systemPool;
	const unsigned int handle = FX_SpawnEffect(system, def, startMsec, origin, axis, FX_NO_DOBJ, FX_NO_BONE, 0xFF, 0, ENTITYNUM_NONE,
	                                           &orIdentity, false, 0, -1, 1.0f, 0x40);
	FX_EffectRemoveBaseRefByHandle(system, handle);
	return handle;
}

// 0059BA60  EffectsCore/fx_system.cpp:2570 (14024AFE0)
void FX_ThroughWithEffect(const FxSystem *system, FxEffect *effect, bool forcekill)
{
	if (!(effect->status & FX_STATUS_REF_COUNT_MASK))
		return;
	FX_AcquireEffectLock(effect);
	if (forcekill)
	{
		FX_KillEffect(system, effect, effect, effect->def);
	}
	else
	{
		if (effect->status & FX_STATUS_HAS_PENDING_LOOP_ELEMS)
			_InterlockedOr(&effect->status2, 1);
		FX_StopEffect(system, effect);
	}
	FX_EffectRemoveBaseRef(system, effect);
	FX_ReleaseEffectLock(effect);
}
#endif
