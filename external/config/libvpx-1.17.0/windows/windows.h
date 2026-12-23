/* What libvpx needs of <windows.h>, <process.h> and <errno.h>: once-only setup, the clock, and the threads and semaphores
   of its encoder. */
#pragma once
typedef long LONG;
typedef unsigned long DWORD;
typedef void *HANDLE;
typedef struct { void *Ptr; } SRWLOCK, CONDITION_VARIABLE;
#define WINAPI_FAMILY_PARTITION(x) 1
#define _WIN32_WINNT 0x0600
#define WAIT_OBJECT_0 0
#define WINAPI __stdcall
#define EBUSY 16
#define INFINITE 0xFFFFFFFF
#define TRUE 1
#define THREAD_PRIORITY_ABOVE_NORMAL 1

HANDLE __stdcall CreateSemaphoreW(void *attributes, LONG initial, LONG maximum, const unsigned short *name);
#define CreateSemaphore CreateSemaphoreW
int __stdcall ReleaseSemaphore(HANDLE semaphore, LONG count, LONG *previous);
DWORD __stdcall WaitForSingleObject(HANDLE handle, DWORD milliseconds);
int __stdcall CloseHandle(HANDLE handle);
int __stdcall SetThreadPriority(HANDLE thread, int priority);
void __stdcall Sleep(DWORD milliseconds);
__UINTPTR_TYPE__ _beginthreadex(void *security, unsigned stackSize, unsigned(__stdcall *start)(void *), void *argument,
                                unsigned flags, unsigned *id);

typedef union { long long QuadPart; } LARGE_INTEGER;
int __stdcall QueryPerformanceCounter(LARGE_INTEGER *count);
int __stdcall QueryPerformanceFrequency(LARGE_INTEGER *frequency);

typedef struct {
    DWORD dwOemId, dwPageSize;
    void *lpMinimumApplicationAddress, *lpMaximumApplicationAddress;
    __UINTPTR_TYPE__ dwActiveProcessorMask;
    DWORD dwNumberOfProcessors, dwProcessorType, dwAllocationGranularity;
    unsigned short wProcessorLevel, wProcessorRevision;
} SYSTEM_INFO, *LPSYSTEM_INFO;
_Static_assert(sizeof(SYSTEM_INFO) == 0x30, "SYSTEM_INFO");
void __stdcall GetSystemInfo(SYSTEM_INFO *info);
#define GetNativeSystemInfo GetSystemInfo  /* the same for a 64-bit program, and the exe imports it */

void __stdcall InitializeSRWLock(SRWLOCK *lock);
void __stdcall AcquireSRWLockExclusive(SRWLOCK *lock);
void __stdcall ReleaseSRWLockExclusive(SRWLOCK *lock);
unsigned char __stdcall TryAcquireSRWLockExclusive(SRWLOCK *lock);
void __stdcall InitializeConditionVariable(CONDITION_VARIABLE *condition);
void __stdcall WakeConditionVariable(CONDITION_VARIABLE *condition);
void __stdcall WakeAllConditionVariable(CONDITION_VARIABLE *condition);
int __stdcall SleepConditionVariableSRW(CONDITION_VARIABLE *condition, SRWLOCK *lock, DWORD milliseconds, unsigned long flags);

#define InterlockedCompareExchange(target, value, expected) __sync_val_compare_and_swap(target, expected, value)
#define InterlockedIncrement(target) __sync_add_and_fetch(target, 1)
