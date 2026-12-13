// enhanced/include/enhanced/gfx_vk/vk_lock.h: the locks around the renderer's state that the engine's threads share
// (its loading threads, the render thread and the workers), as the Direct3D 11 runtime's own locks make its device
// free-threaded. A lock is an int, 0 while free. A waiter pauses, then gives its processor up: the holder may be
// waiting for the GPU (an upload batch's fence), which on a software rasterizer is the same processors.
//
// Freestanding: no C++ library.
#pragma once
#ifdef T6_VULKAN
#include <stdint.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sched.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace gfxvk {

inline void YieldThread()
{
#ifdef _WIN32
	SwitchToThread();
#else
	sched_yield();
#endif
}

inline uint32_t CurrentThread()
{
#ifdef _WIN32
	return static_cast<uint32_t>(GetCurrentThreadId());
#else
	return static_cast<uint32_t>(syscall(SYS_gettid));
#endif
}

inline void AcquireLock(volatile int *flag)
{
	uint32_t spins = 0;
	while (__atomic_exchange_n(flag, 1, __ATOMIC_ACQUIRE) != 0)
	{
		while (__atomic_load_n(flag, __ATOMIC_RELAXED) != 0)
		{
			if (++spins < 64)
				__builtin_ia32_pause();
			else
				YieldThread();
		}
	}
}

inline void ReleaseLock(volatile int *flag)
{
	__atomic_store_n(flag, 0, __ATOMIC_RELEASE);
}

// Held for the scope.
struct Lock
{
	volatile int *flag;
	explicit Lock(volatile int *f) : flag(f) { AcquireLock(flag); }
	~Lock() { ReleaseLock(flag); }
	Lock(const Lock &) = delete;
	Lock &operator=(const Lock &) = delete;
};

// A lock the thread holding it may take again (a function that takes it calling another that does).
struct RecursiveLockState
{
	volatile int flag;
	volatile uint32_t owner;  // the holding thread, 0 when free
	uint32_t depth;           // the holder's
};

struct RecursiveLock
{
	RecursiveLockState *state;
	explicit RecursiveLock(RecursiveLockState *s) : state(s)
	{
		const uint32_t self = CurrentThread();
		if (__atomic_load_n(&state->owner, __ATOMIC_RELAXED) == self)
		{
			++state->depth;
			return;
		}
		AcquireLock(&state->flag);
		__atomic_store_n(&state->owner, self, __ATOMIC_RELAXED);
		state->depth = 1;
	}
	~RecursiveLock()
	{
		if (--state->depth != 0)
			return;
		__atomic_store_n(&state->owner, 0u, __ATOMIC_RELAXED);
		ReleaseLock(&state->flag);
	}
	RecursiveLock(const RecursiveLock &) = delete;
	RecursiveLock &operator=(const RecursiveLock &) = delete;
};

}  // namespace gfxvk
#endif
