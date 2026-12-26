// sound/snd_public_async.cpp, snd_public_async_q.cpp and snd_bank.cpp, Store build. Comments give the server and
// Store MP's address.
#define T6_SOURCE "sound/snd_public_async.cpp"
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"

#include <string.h>

#include "gfx_d3d/r_dx.h"
#include "qcommon/qcommon.h"
#include "t6_static.h"
#include "win32/win_shared.h"

extern "C" int tolower(int c);

struct jqWorkerCmd;
extern jqWorkerCmd updatesound_workerWorkerCmd;
T6_STATIC volatile long snd_update_fence T6_AT("", "snd_update_fence");
T6_STATIC volatile long snd_update_start T6_AT("", "snd_update_start");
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
	long expected = 0;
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
