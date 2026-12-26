// sound/snd_public_async_q.cpp, Store queue layouts.
#pragma once
#ifdef T6_STORE
#include "sound/snd_public_async_store.h"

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
#endif
