// bdCore/bdThread. The platform owns the thread handle. bdThread owns
// the argument copy until join or destruction.
#ifdef T6_STORE
#include <string.h>

#include "demonware/bd_thread_store.h"

using namespace BdThreads;

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void BdFree(void *);
extern "C" void BdRunnableStart(Runnable *);
extern "C" bool BdPlatformThreadCreate(int (*)(ThreadArgs *), ThreadArgs *, void **, int, unsigned, void *);
extern "C" bool BdPlatformThreadResume(void **, ThreadArgs *, unsigned);
extern "C" void BdPlatformThreadJoin(void **);
extern "C" void BdPlatformThreadClose(void **);

extern "C" Thread *BdConstructThread(Thread *self, Runnable *runnable, int priority, unsigned stackSize)
{
	self->m_runnable = runnable;
	self->m_threadArgs = {nullptr, runnable, self};
	self->m_isRunning = false;
	self->m_stackSize = stackSize;
	self->m_priority = priority;
	return self;
}

extern "C" void BdDeleteThread(Thread *self)
{
	if (self->m_threadArgs.m_args)
	{
		BdFree(self->m_threadArgs.m_args);
		self->m_threadArgs.m_args = nullptr;
	}
	BdPlatformThreadClose(&self->m_handle);
	self->m_runnable = nullptr;
	BdFree(self);
}

extern "C" bool BdThreadIsRunning(const Thread *self)
{
	return self->m_isRunning;
}

extern "C" void BdThreadJoin(Thread *self)
{
	BdPlatformThreadJoin(&self->m_handle);
	if (self->m_threadArgs.m_args)
	{
		BdFree(self->m_threadArgs.m_args);
		self->m_threadArgs.m_args = nullptr;
	}
}

extern "C" void BdThreadStop(Thread *self)
{
	Runnable *runnable = self->m_runnable;
	reinterpret_cast<void (*)(Runnable *)>(runnable->vtable[2])(runnable);
}

extern "C" int BdThreadProc(ThreadArgs *args)
{
	Runnable *runnable = args->m_runnable;
	int result = reinterpret_cast<int (*)(Runnable *, void *)>(runnable->vtable[1])(runnable, args->m_args);
	args->m_thread->m_isRunning = false;
	return result;
}

// B1406. The running flag remains set after a create or resume failure.
extern "C" bool BdThreadStart(Thread *self, const void *args, __SIZE_TYPE__ size)
{
	if (!self->m_runnable || self->m_isRunning)
	{
		self->m_threadArgs.m_args = nullptr;
		return false;
	}
	self->m_threadArgs.m_args = nullptr;
	if (size)
	{
		self->m_threadArgs.m_args = BdAllocate(size);
		memcpy(self->m_threadArgs.m_args, args, size);
	}

	self->m_isRunning = true;
	BdRunnableStart(self->m_runnable);
	return BdPlatformThreadCreate(BdThreadProc, &self->m_threadArgs, &self->m_handle,
	                              self->m_priority, self->m_stackSize, nullptr) &&
	       BdPlatformThreadResume(&self->m_handle, &self->m_threadArgs, sizeof(ThreadArgs));
}
#endif
