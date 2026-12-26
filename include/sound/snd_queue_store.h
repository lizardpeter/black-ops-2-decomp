// sound/snd_public_async_q.cpp, Store queue layouts.
#pragma once
#ifdef T6_STORE
#include "sound/snd_notify_store.h"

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

// The Store's SndLocal notification fields, named as in the server PDB.
enum { NOTIFY_QUEUE_SIZE = 512 };
struct SndNotifyQueue
{
	SndNotify *notify_q[NOTIFY_QUEUE_SIZE];
	unsigned int notify_q_head;
	unsigned int notify_q_tail;
};
static_assert(__builtin_offsetof(SndNotifyQueue, notify_q_head) == 0x1000 &&
              __builtin_offsetof(SndNotifyQueue, notify_q_tail) == 0x1004, "SndNotifyQueue (Store)");

extern "C" SndNotifyQueue store_sndNotifyQueue;  // name made up
#endif
