// sound/snd_public_async_q.cpp and snd_bank.cpp, Store build. Each comment gives the server's address, file and line and the
// Store MP's address.
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"

#include <string.h>

#include "gfx_d3d/r_dx.h"

extern "C" int tolower(int c);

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
