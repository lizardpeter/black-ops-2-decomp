// sound/snd_public_async_q.cpp and snd_bank.cpp, Store build. Each comment gives the server's address, file and line and the
// Store MP's address.
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"

#include <string.h>

#include "gfx_d3d/r_dx.h"
#include "qcommon/qcommon.h"

extern "C" int tolower(int c);
extern "C" void *_InterlockedCompareExchangePointer(void *volatile *destination, void *exchange, void *comparand);
extern "C" long _InterlockedIncrement(long volatile *addend);
extern "C" long _InterlockedDecrement(long volatile *addend);
#pragma intrinsic(_InterlockedCompareExchangePointer, _InterlockedIncrement, _InterlockedDecrement)

// Parts of g_snd (names from the server's SndLocal, with g_snd_ before them)
extern int g_snd_magic;
extern SndCommand *volatile g_snd_commandFreeList;
extern volatile long g_snd_commandInUse;
extern SndNotify *volatile g_snd_notifyFreeList;
extern volatile long g_snd_notifyInUse;
extern int g_snd_frameNotifyCount;
enum { SND_MAGIC = 0x23459876, NOTIFY_QUEUE_SIZE = 0x200 };
struct SndNotifyQueue
{
	SndNotify *notify_q[NOTIFY_QUEUE_SIZE];
	unsigned int notify_q_head;
	unsigned int notify_q_tail;
};
extern SndNotifyQueue store_sndNotifyQueue;            // name made up
extern CRITICAL_SECTION store_sndNotifyPushCritSect;  // name made up: CRITSECT_SOUND_NOTIFY_PUSH
void SND_UpdateWait();
void SND_NotifyProcess(const SndNotify *cmd);

// 008ADAF0  sound/snd.cpp:2597 (inlined)
static inline void SND_ErrorIfSoundGlobalsTrashed()
{
	if (g_snd_init && g_snd_magic != SND_MAGIC)
		Com_Error(ERR_DROP, "The sound globals have been overwritten %x\n", g_snd_magic);
}

// g_snd's queue of commands, which the sound thread empties from the tail on (names from the server's SndLocal; the Store's
// g_snd isn't mapped)
enum { COMMAND_QUEUE_SIZE = 0x400 };
struct SndCommandQueue
{
	SndCommand *command_q[COMMAND_QUEUE_SIZE];
	unsigned int command_q_head;
	unsigned int command_q_tail;
};
static_assert(sizeof(SndCommandQueue) == 0x2008, "SndCommandQueue");
extern SndCommandQueue store_sndCommandQueue;         // name made up
extern CRITICAL_SECTION store_sndCommandPushCritSect;  // name made up: CRITSECT_SOUND_COMMAND_PUSH

// 008C40C0  sound/snd_public_async_q.cpp:123 (14056E140): waits for the sound thread while there is none
SndCommand *SND_GetNewCommand()
{
	SND_ErrorIfSoundGlobalsTrashed();
	SndCommand *cmd;
	while (true)
	{
		cmd = g_snd_commandFreeList;
		if (!cmd)
			SND_UpdateWait();
		else if (_InterlockedCompareExchangePointer(reinterpret_cast<void *volatile *>(&g_snd_commandFreeList), cmd->next, cmd) == cmd)
			break;
	}
	cmd->type = static_cast<SndCommandType>(0);  // SND_COMMAND_NOP
	cmd->next = nullptr;
	_InterlockedIncrement(&g_snd_commandInUse);
	return cmd;
}

// 008C4EA0  sound/snd_public_async_q.cpp:737 (14056F720)
SndNotify *SND_GetNewNotify()
{
	SND_ErrorIfSoundGlobalsTrashed();
	SndNotify *notify;
	do
	{
		notify = g_snd_notifyFreeList;
		if (!notify)
			return nullptr;
	} while (_InterlockedCompareExchangePointer(reinterpret_cast<void *volatile *>(&g_snd_notifyFreeList), notify->next, notify) != notify);
	notify->type = SND_NOTIFY_NOP;
	notify->next = nullptr;
	_InterlockedIncrement(&g_snd_notifyInUse);
	return notify;
}

// 008C5190  sound/snd_public_async_q.cpp:835 (14056FA10): with the queue full it is lost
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
	LeaveCriticalSection(&store_sndNotifyPushCritSect);
}

// 008C5350  sound/snd_public_async_q.cpp:874 (14056FA70)
SndNotify *SND_NotifyPeek()
{
	if (store_sndNotifyQueue.notify_q_tail == store_sndNotifyQueue.notify_q_head)
		return nullptr;
	return store_sndNotifyQueue.notify_q[store_sndNotifyQueue.notify_q_tail];
}

// 008C5000  sound/snd_public_async_q.cpp:775 (inlined)
static inline void SND_NotifyFree(SndNotify *notify)
{
	notify->type = SND_NOTIFY_NOP;
	SndNotify *head;
	do
	{
		head = g_snd_notifyFreeList;
		notify->next = head;
	} while (_InterlockedCompareExchangePointer(reinterpret_cast<void *volatile *>(&g_snd_notifyFreeList), notify, head) != head);
	_InterlockedDecrement(&g_snd_notifyInUse);
}

// 008C54C0  sound/snd_public_async_q.cpp:900 (14056FA90; SND_NotifyPop inlined, 008C5400)
void SND_NotifyPump()
{
	int count = 0;
	while (SndNotify *notify = SND_NotifyPeek())
	{
		SND_NotifyProcess(notify);
		SND_NotifyFree(notify);
		store_sndNotifyQueue.notify_q[store_sndNotifyQueue.notify_q_tail] = nullptr;
		store_sndNotifyQueue.notify_q_tail = (store_sndNotifyQueue.notify_q_tail + 1) & (NOTIFY_QUEUE_SIZE - 1);
		++count;
	}
	g_snd_frameNotifyCount = count;
}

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
