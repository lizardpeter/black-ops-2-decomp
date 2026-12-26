// Native scheduling probe. Both sides see the same advancing timeGetTime and worker submission boundary.
#include "sound/snd_queue_store.h"
#include "qcommon/qcommon.h"
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include <windows.h>
#include <cstdarg>
#include <cstring>

#define MS __attribute__((ms_abi))

int g_snd_init;
extern "C" { int g_snd_magic; }
bool win_noSound;
volatile LONG snd_update_fence, snd_update_start;
int sys_timeBase, initialized;
jqWorkerCmd updatesound_workerWorkerCmd;

struct State
{
	int *init, *magic;
	bool *silent;
	volatile LONG *fence, *start;
	int *base, *clockInitialized;
	jqWorkerCmd *worker;
};
static State host = {&g_snd_init, &g_snd_magic, &win_noSound, &snd_update_fence, &snd_update_start,
                     &sys_timeBase, &initialized, &updatesound_workerWorkerCmd};
static State *current;
static bool dedicated;
static unsigned int now;
struct Trace
{
	unsigned int calls, data, magic;
	int code, format, worker, submittedFence, submittedStart, fence, start, base, clockInitialized;
};
static Trace logData;

bool Com_IsDedicatedServer()
{
	logData.calls = logData.calls * 10 + 1;
	return dedicated;
}
extern "C" MS bool dedicated_hook() { return Com_IsDedicatedServer(); }

static void error(int code, const char *format, unsigned int magic)
{
	logData.calls = logData.calls * 10 + 2;
	logData.code = code;
	logData.format = !std::strcmp(format, "The sound globals have been overwritten %x\n");
	logData.magic = magic;
}
void Com_Error(errorParm_t code, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	error(code, format, va_arg(args, int));
	va_end(args);
}
extern "C" MS void error_hook(int code, const char *format, unsigned int magic) { error(code, format, magic); }

extern "C" DWORD timeGetTime()
{
	logData.calls = logData.calls * 10 + 3;
	now += 3;
	return now - 3;
}
extern "C" MS DWORD clock_hook() { return timeGetTime(); }

extern "C" void Store_UI_NotifyFlag(const void *worker, unsigned char *data)
{
	logData.calls = logData.calls * 10 + 4;
	logData.worker = worker == current->worker;
	std::memcpy(&logData.data, data, sizeof(logData.data));
	logData.submittedStart = *current->start;
	logData.submittedFence = *current->fence;
}
extern "C" MS void submit_hook(const void *worker, unsigned char *data) { Store_UI_NotifyFlag(worker, data); }

extern "C" int compare(State *original, void *entry, int flags, int minimum, unsigned int tick, int last)
{
	Trace result[2] = {};
	for (int i = 0; i < 2; ++i)
	{
		current = i ? &host : original;
		dedicated = flags & 1;
		*current->silent = flags & 2;
		*current->init = flags & 4;
		*current->magic = flags & 8 ? 0x12345678 : 0x23459876;
		*current->fence = flags & 16 ? 1 : 0;
		*current->start = last;
		*current->base = 100;
		*current->clockInitialized = flags & 32 ? 0 : 1;
		now = tick;
		logData = {};
		if (i)
			SND_PossiblyUpdate(minimum);
		else
			reinterpret_cast<void (MS *)(int)>(entry)(minimum);
		result[i] = logData;
		result[i].base = *current->base;
		result[i].clockInitialized = *current->clockInitialized;
		result[i].fence = *current->fence;
		result[i].start = *current->start;
	}
	return std::memcmp(&result[0], &result[1], sizeof(Trace));
}

SndCommandQueue store_sndCommandQueue;

extern "C" int peek_commands(void *entry, SndCommandQueue *queue)
{
	auto peek = reinterpret_cast<SndCommand *(MS *)()>(entry);
	SndCommand first = {}, last = {};
	for (unsigned int tail = 0; tail < COMMAND_QUEUE_SIZE; ++tail)
	{
		for (unsigned int n = 0; n < 3; ++n)
		{
			unsigned int head = (tail + n) % COMMAND_QUEUE_SIZE;
			queue->command_q_head = store_sndCommandQueue.command_q_head = head;
			queue->command_q_tail = store_sndCommandQueue.command_q_tail = tail;
			queue->command_q[tail] = store_sndCommandQueue.command_q[tail] = tail % 2 ? &first : &last;
			if (peek() != SND_CommandPeek() || std::memcmp(queue, &store_sndCommandQueue, sizeof(*queue)))
				return 1;
		}
	}
	return 0;
}

SndNotifyQueue store_sndNotifyQueue;

extern "C" int peek_notifications(void *entry, SndNotifyQueue *queue)
{
	auto peek = reinterpret_cast<SndNotify *(MS *)()>(entry);
	SndNotify first = {}, last = {};
	for (unsigned int tail = 0; tail < NOTIFY_QUEUE_SIZE; ++tail)
	{
		for (unsigned int n = 0; n < 3; ++n)
		{
			unsigned int head = (tail + n) % NOTIFY_QUEUE_SIZE;
			queue->notify_q_head = store_sndNotifyQueue.notify_q_head = head;
			queue->notify_q_tail = store_sndNotifyQueue.notify_q_tail = tail;
			queue->notify_q[tail] = store_sndNotifyQueue.notify_q[tail] = tail % 2 ? &first : &last;
			if (peek() != SND_NotifyPeek() || std::memcmp(queue, &store_sndNotifyQueue, sizeof(*queue)))
				return 1;
		}
	}
	return 0;
}
