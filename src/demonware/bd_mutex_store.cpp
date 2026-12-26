// bdCore/bdThread/bdMutex.cpp and its Win32 platform implementation.
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"
#include <windows.h>

WINBASEAPI void WINAPI InitializeCriticalSection(LPCRITICAL_SECTION);
WINBASEAPI DWORD WINAPI SetCriticalSectionSpinCount(LPCRITICAL_SECTION, DWORD);
WINBASEAPI void WINAPI DeleteCriticalSection(LPCRITICAL_SECTION);
extern "C" void BdFree(void *);

namespace
{
struct Mutex
{
	CRITICAL_SECTION storage;
	CRITICAL_SECTION *handle;
};

struct CVMutex
{
	BdReferencable reference;
	Mutex mutex;
};

static_assert(__builtin_offsetof(Mutex, handle) == 0x28);
static_assert(sizeof(CVMutex) == 0x40);
}

extern "C" CRITICAL_SECTION *BdPlatformMutexCreate(CRITICAL_SECTION *storage)
{
	InitializeCriticalSection(storage);
	SetCriticalSectionSpinCount(storage, 4000);
	return storage;
}

extern "C" bool BdPlatformMutexDestroy(CRITICAL_SECTION **handle)
{
	if (*handle)
	{
		DeleteCriticalSection(*handle);
		*handle = nullptr;
	}
	return true;
}

extern "C" bool BdPlatformMutexLock(CRITICAL_SECTION **handle)
{
	EnterCriticalSection(*handle);
	return true;
}

extern "C" bool BdPlatformMutexUnlock(CRITICAL_SECTION **handle)
{
	LeaveCriticalSection(*handle);
	return true;
}

extern "C" Mutex *BdConstructMutex(Mutex *self)
{
	self->handle = BdPlatformMutexCreate(&self->storage);
	return self;
}

extern "C" void BdDestroyMutex(Mutex *self)
{
	BdPlatformMutexDestroy(&self->handle);
}

extern "C" void BdMutexLock(Mutex *self)
{
	BdPlatformMutexLock(&self->handle);
}

extern "C" CRITICAL_SECTION *BdMutexGetHandle(const Mutex *self)
{
	return self->handle;
}

extern "C" void BdMutexUnlock(Mutex *self)
{
	BdPlatformMutexUnlock(&self->handle);
}

extern "C" CVMutex *BdDeleteCVMutex(CVMutex *self, unsigned flags)
{
	BdDestroyMutex(&self->mutex);
	BdDestroyReferencable(&self->reference);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}
#endif
