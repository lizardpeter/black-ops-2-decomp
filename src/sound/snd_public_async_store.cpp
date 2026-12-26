// sound/snd_public_async.cpp, snd_public_async_q.cpp and snd_bank.cpp, Store build. Comments give the server and
// Store MP's address.
#define T6_SOURCE "sound/snd_public_async.cpp"
#ifdef T6_STORE
#include "sound/snd_queue_store.h"

#include <string.h>

#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_pipeline_state_store.h"  // jqWorkerCmd
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "win32/win_shared.h"

extern "C" int tolower(int c);

extern jqWorkerCmd updatesound_workerWorkerCmd;
extern jqWorkerCmd snd_occlusionWorkerCmd;
void Sys_AssistAndWaitWorkerCmdInternal(jqBatchGroup *group);
void jqFlush(jqBatchGroup *group, unsigned long long count);
static_assert(__builtin_offsetof(jqModule, Group) == 0x18, "jqModule::Group");
T6_STATIC volatile LONG snd_update_fence T6_AT("", "snd_update_fence");
T6_STATIC volatile LONG snd_update_start T6_AT("", "snd_update_start");
extern "C" int g_snd_magic;  // name made up: SndLocal::magic, just before init

// Sys_AddWorkerCmdInternal, called here with two arguments. Keep the existing hybrid name shared with UI_Refresh.
extern "C" void Store_UI_NotifyFlag(const void *, unsigned char *);

// 008ADAF0  sound/snd.cpp:2597 (inlined)
static void SND_ErrorIfSoundGlobalsTrashed()
{
	if (g_snd_init && g_snd_magic != 0x23459876)
		Com_Error(ERR_DROP, "The sound globals have been overwritten %x\n", g_snd_magic);
}

static bool SND_TryBeginUpdate()
{
	LONG expected = 0;
	return __atomic_compare_exchange_n(&snd_update_fence, &expected, 1, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

static void SND_ScheduleUpdate()
{
	snd_update_start = Sys_Milliseconds();
	unsigned int unused = 0;
	Store_UI_NotifyFlag(&updatesound_workerWorkerCmd, reinterpret_cast<unsigned char *>(&unused));
}

// 008C33E0  sound/snd_public_async.cpp:2222 (14056DF00)
void SND_PossiblyUpdate(int minUpdateMs)
{
#ifdef T6_STORE_SP
	if (win_noSound)
#else
	if (!SND_IsAvailable())
#endif
		return;
	SND_ErrorIfSoundGlobalsTrashed();
	if (!SND_TryBeginUpdate())
		return;

	// The elapsed time is a wrapping 32-bit subtraction followed by a signed comparison.
	const unsigned int now = Sys_Milliseconds();
	if (static_cast<int>(now - snd_update_start) > minUpdateMs)
		SND_ScheduleUpdate();  // the worker releases the fence
	else
		snd_update_fence = 0;
}

static jqBatchGroup *SND_WorkerGroup(const jqWorkerCmd &cmd)
{
	return &static_cast<jqModule *>(cmd.module)->Group;
}

// 008C3480  sound/snd_public_async.cpp:2270 (14056E000)
void SND_UpdateWait()
{
	SND_ErrorIfSoundGlobalsTrashed();
	while (!SND_TryBeginUpdate())
	{
		SND_ErrorIfSoundGlobalsTrashed();
		Sys_AssistAndWaitWorkerCmdInternal(SND_WorkerGroup(updatesound_workerWorkerCmd));
	}
	SND_ScheduleUpdate();
	Sys_AssistAndWaitWorkerCmdInternal(SND_WorkerGroup(updatesound_workerWorkerCmd));
	jqFlush(SND_WorkerGroup(snd_occlusionWorkerCmd), 0);  // SND_LosOcclusionSync inlined
}

// 008C3880  sound/snd_public_async.cpp:2514 (14056E100)
void SND_Shutdown()
{
	if (!g_snd_init)
		return;
	SND_NotifyPump();
	if (SndCommand *cmd = SND_GetNewCommand())
	{
		cmd->type = SND_COMMAND_SHUTDOWN;
		SND_CommandPush(cmd);
	}
	SND_UpdateWait();
}

// Names made up for the two SndLocal fields immediately before command_id_commit.
extern "C" SndCommand *g_snd_commandFreeList;
extern "C" unsigned int g_snd_commandInUse;

// 008C40C0  sound/snd_public_async_q.cpp:123 (14056E140)
SndCommand *SND_GetNewCommand()
{
	SND_ErrorIfSoundGlobalsTrashed();
	for (;;)
	{
		SndCommand *cmd = __atomic_load_n(&g_snd_commandFreeList, __ATOMIC_RELAXED);
		if (!cmd)
		{
			SND_UpdateWait();  // B0725: no exit if updates never free another command
			continue;
		}
		if (__atomic_compare_exchange_n(&g_snd_commandFreeList, &cmd, cmd->next, false,
		                                __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
		{
			cmd->type = SND_COMMAND_NOP;
			cmd->next = nullptr;
			__atomic_fetch_add(&g_snd_commandInUse, 1u, __ATOMIC_SEQ_CST);
			return cmd;
		}
	}
}

extern CRITICAL_SECTION store_sndCommandPushCritSect;  // name made up: CRITSECT_SOUND_COMMAND_PUSH

// 008C42A0  sound/snd_public_async_q.cpp:200 (14056E1B0): with the queue full the command is wiped, and lost
void SND_CommandPush(SndCommand *cmd)
{
	EnterCriticalSection(&store_sndCommandPushCritSect);
	const unsigned int head = store_sndCommandQueue.command_q_head;
	const unsigned int next = (head + 1) & (COMMAND_QUEUE_SIZE - 1);
	if (next != store_sndCommandQueue.command_q_tail)
	{
		store_sndCommandQueue.command_q[head] = cmd;
		store_sndCommandQueue.command_q_head = next;
	}
	else
	{
		memset(cmd, 0, sizeof(*cmd));
	}
	LeaveCriticalSection(&store_sndCommandPushCritSect);
}

// 008C4430  sound/snd_public_async_q.cpp:230 (14056E230)
SndCommand *SND_CommandPeek()
{
	const unsigned int tail = store_sndCommandQueue.command_q_tail;
	return tail == store_sndCommandQueue.command_q_head ? nullptr : store_sndCommandQueue.command_q[tail];
}

extern "C"
{
	extern SndNotify *g_snd_notifyFreeList;
	extern unsigned int g_snd_notifyInUse;
	extern unsigned int g_snd_frameNotifyCount;
	extern CRITICAL_SECTION store_sndNotifyPushCritSect;
}

// 008C4EA0  sound/snd_public_async_q.cpp:737 (14056F720)
SndNotify *SND_GetNewNotify()
{
	SND_ErrorIfSoundGlobalsTrashed();
	while (SndNotify *cmd = __atomic_load_n(&g_snd_notifyFreeList, __ATOMIC_RELAXED))
	{
		if (__atomic_compare_exchange_n(&g_snd_notifyFreeList, &cmd, cmd->next, false,
		                                __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
		{
			cmd->type = SND_NOTIFY_NOP;
			cmd->next = nullptr;
			__atomic_fetch_add(&g_snd_notifyInUse, 1u, __ATOMIC_SEQ_CST);
			return cmd;
		}
	}
	return nullptr;
}

// 008C5190  sound/snd_public_async_q.cpp:835 (14056FA10)
void SND_NotifyPush(SndNotify *cmd)
{
	EnterCriticalSection(&store_sndNotifyPushCritSect);
	const unsigned int head = store_sndNotifyQueue.notify_q_head;
	const unsigned int next = (head + 1) & (NOTIFY_QUEUE_SIZE - 1);
	if (next != store_sndNotifyQueue.notify_q_tail)
	{
		store_sndNotifyQueue.notify_q[head] = cmd;
		store_sndNotifyQueue.notify_q_head = next;
	}
	// B0726: a full queue loses the notification without freeing it.
	LeaveCriticalSection(&store_sndNotifyPushCritSect);
}

// 008C5350  sound/snd_public_async_q.cpp:874 (14056FA70)
SndNotify *SND_NotifyPeek()
{
	const unsigned int tail = store_sndNotifyQueue.notify_q_tail;
	return tail == store_sndNotifyQueue.notify_q_head ? nullptr : store_sndNotifyQueue.notify_q[tail];
}

// 008C54C0  sound/snd_public_async_q.cpp:900 (14056FA90; SND_NotifyFree and SND_NotifyPop inlined)
void SND_NotifyPump()
{
	unsigned int count = 0;
	while (SndNotify *cmd = SND_NotifyPeek())
	{
		SND_NotifyProcess(cmd);
		cmd->type = SND_NOTIFY_NOP;
		SndNotify *head;
		do
		{
			head = __atomic_load_n(&g_snd_notifyFreeList, __ATOMIC_RELAXED);
			cmd->next = head;
		} while (!__atomic_compare_exchange_n(&g_snd_notifyFreeList, &head, cmd, false,
		                                      __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST));
		__atomic_fetch_sub(&g_snd_notifyInUse, 1u, __ATOMIC_SEQ_CST);
		store_sndNotifyQueue.notify_q[store_sndNotifyQueue.notify_q_tail] = nullptr;
		store_sndNotifyQueue.notify_q_tail = (store_sndNotifyQueue.notify_q_tail + 1) & (NOTIFY_QUEUE_SIZE - 1);
		++count;
	}
	g_snd_frameNotifyCount = count;
}

// 008B4F90  sound/snd_bank.cpp:1219 (140571700; SND_HashName inlined): 0 only for no name
unsigned int SND_FindAliasId(const char *name)
{
	if (!name || !*name)
		return 0;
	unsigned int hash = 0x1505;
	const unsigned int length = static_cast<unsigned int>(strlen(name));
	for (unsigned int i = 0; i < length; ++i)
		hash = hash * 0x1003F + static_cast<unsigned int>(tolower(name[i]));
	return hash ? hash : 1;
}
#endif
