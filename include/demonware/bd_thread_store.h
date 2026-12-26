#pragma once

namespace BdThreads
{
struct Runnable
{
	void **vtable;
	bool m_stop;
};

struct Thread;
struct ThreadArgs
{
	void *m_args;
	Runnable *m_runnable;
	Thread *m_thread;
};

struct Thread
{
	Runnable *m_runnable;
	ThreadArgs m_threadArgs;
	void *m_handle;
	bool m_isRunning;
	unsigned m_stackSize;
	int m_priority;
};

static_assert(__builtin_offsetof(Thread, m_handle) == 0x20);
static_assert(__builtin_offsetof(Thread, m_isRunning) == 0x28);
static_assert(sizeof(ThreadArgs) == 0x18);

extern "C" Runnable *BdConstructRunnable(Runnable *);
extern "C" void BdDestroyRunnable(Runnable *);
extern "C" Thread *BdConstructThread(Thread *, Runnable *, int, unsigned);
extern "C" void BdDeleteThread(Thread *);
extern "C" void BdThreadJoin(Thread *);
extern "C" bool BdThreadStart(Thread *, const void *, __SIZE_TYPE__);
}
