// Store sound worker and its inlined command pump.
#define T6_SOURCE "sound/snd_public_async.cpp"
#ifdef T6_STORE
#include "sound/snd_queue_store.h"
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include "t6_static.h"
#include <string.h>

T6_STATIC volatile LONG snd_update_fence T6_AT("", "snd_update_fence");
extern "C" SndCommand *g_snd_commandFreeList;
extern "C" unsigned int g_snd_commandInUse;

// SndLocal fields used by the Store's sound update worker. The standalone global names are made up.
extern "C"
{
	extern bool g_snd_command_process_flag;
	extern unsigned int g_snd_frameCommandCount;
	extern unsigned int g_snd_commandPumpUsec;
	extern unsigned int g_snd_frameUsec;
}
void SND_CommandProcess(const SndCommand *cmd);
void SNDL_Update();
void jqFreeBatchData(void *data);

#ifndef T6_STORE_SP
extern double msecPerRawTimerTick;

static unsigned long long SND_ReadTimer()
{
	LARGE_INTEGER counter;
	QueryPerformanceCounter(&counter);
	return counter.QuadPart;
}

static unsigned int SND_ElapsedUsec(unsigned long long start)
{
	const unsigned long long elapsed = SND_ReadTimer() - start;
	return static_cast<unsigned int>(static_cast<long long>(elapsed * msecPerRawTimerTick * 1000.0));
}
#endif

// 008C5560  sound/snd_public_async_q.cpp:652 (inlined, including SND_CommandPop and SND_CommandFreeBatch)
static unsigned int SND_CommandPump()
{
#ifndef T6_STORE_SP
	const unsigned long long start = SND_ReadTimer();
#endif
	SndCommand *startFree = nullptr;
	SndCommand *endFree = nullptr;
	unsigned int count = 0;
	unsigned int used;
	do
	{
		SndCommand *commands[8];
		for (used = 0; used < 8; ++used)
		{
			commands[used] = SND_CommandPeek();
			if (!commands[used])
				break;
			store_sndCommandQueue.command_q[store_sndCommandQueue.command_q_tail] = nullptr;
			store_sndCommandQueue.command_q_tail = (store_sndCommandQueue.command_q_tail + 1) & (COMMAND_QUEUE_SIZE - 1);
		}
		for (unsigned int i = 0; i < used; ++i)
		{
			SndCommand *cmd = commands[i];
			++count;
			if (g_snd_command_process_flag)
				SND_CommandProcess(cmd);
			cmd->next = startFree;
			startFree = cmd;
			if (!endFree)
				endFree = cmd;
		}
	} while (used == 8);

	if (startFree)
	{
		SndCommand *head;
		do
		{
			head = __atomic_load_n(&g_snd_commandFreeList, __ATOMIC_RELAXED);
			endFree->next = head;
		} while (!__atomic_compare_exchange_n(&g_snd_commandFreeList, &head, startFree, false,
		                                      __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST));
		__atomic_fetch_sub(&g_snd_commandInUse, count, __ATOMIC_SEQ_CST);
	}
	g_snd_frameCommandCount = count;
#ifdef T6_STORE_SP
	g_snd_commandPumpUsec = 0;
#else
	g_snd_commandPumpUsec = SND_ElapsedUsec(start);
#endif
	return count;
}

// 008C4080  sound/snd_public_async.cpp:2199 (14056DCC0; implementation and SND_Frame inlined)
int updatesound_workerCallback(jqBatch *batch)
{
#ifndef T6_STORE_SP
	const unsigned long long start = SND_ReadTimer();
#endif
	SND_CommandPump();
	if (g_snd_init)
		SNDL_Update();
#ifdef T6_STORE_SP
	g_snd_frameUsec = 0;
#else
	g_snd_frameUsec = SND_ElapsedUsec(start);
#endif
	snd_update_fence = 0;

	const jqWorkerCmd *worker;
	memcpy(&worker, &batch->ParamData[0], sizeof(worker));
	if (worker->dataSize > 0xD0)
		jqFreeBatchData(batch->Input);
	return 0;
}

#endif
