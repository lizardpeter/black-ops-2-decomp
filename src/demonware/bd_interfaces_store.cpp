// Stateless Demonware base interfaces and bdRunnable's cooperative stop flag.
#ifdef T6_STORE
#include "demonware/bd_remote_task.h"
#include "demonware/bd_thread_store.h"

using BdThreads::Runnable;

extern "C" void BdFree(void *);
extern "C" TaskResult::Methods BdTaskResultVtable;

namespace
{
struct Interface
{
	void **vtable;
};

static_assert(__builtin_offsetof(Runnable, m_stop) == 8);

void DeleteStorage(void *object, unsigned flags)
{
	if ((flags & 1) && !(flags & 4))
		BdFree(object);
}
}

extern "C" TaskResult *BdDeleteTaskResult(TaskResult *result, unsigned flags)
{
	result->vtable = &BdTaskResultVtable;
	DeleteStorage(result, flags);
	return result;
}

#define INTERFACE_TEARDOWN(Type, Layout)                              \
	extern "C" void *Bd##Type##Vtable[];                              \
	extern "C" void BdDestroy##Type(Layout *self)                     \
	{                                                                 \
		self->vtable = Bd##Type##Vtable;                              \
	}                                                                 \
	extern "C" Layout *BdDelete##Type(Layout *self, unsigned flags)   \
	{                                                                 \
		self->vtable = Bd##Type##Vtable;                              \
		DeleteStorage(self, flags);                                   \
		return self;                                                  \
	}

#define EMPTY_INTERFACE(Type)                                        \
	INTERFACE_TEARDOWN(Type, Interface)                               \
	extern "C" Interface *BdConstruct##Type(Interface *self)          \
	{                                                                 \
		self->vtable = Bd##Type##Vtable;                              \
		return self;                                                  \
	}

EMPTY_INTERFACE(LobbyEventHandler)
EMPTY_INTERFACE(PacketInterceptor)
EMPTY_INTERFACE(UploadInterceptor)
EMPTY_INTERFACE(LobbyConnectionListener)
INTERFACE_TEARDOWN(Runnable, Runnable)
#undef EMPTY_INTERFACE
#undef INTERFACE_TEARDOWN

extern "C" Runnable *BdConstructRunnable(Runnable *self)
{
	self->m_stop = false;
	self->vtable = BdRunnableVtable;
	return self;
}

extern "C" void BdRunnableStart(Runnable *self)
{
	self->m_stop = false;
}

extern "C" void BdRunnableStop(Runnable *self)
{
	self->m_stop = true;
}
#endif
