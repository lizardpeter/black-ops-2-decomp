// Sound worker replay: compare the queue as each group is dispatched and the complete returned free list.
#include "sound/snd_queue_store.h"
#include "gfx_d3d/r_dx.h"
#include "gfx_d3d/r_pipeline_state_store.h"
#include <cstring>

#define MS __attribute__((ms_abi))
int updatesound_workerCallback(jqBatch *batch);
SndCommandQueue store_sndCommandQueue;
volatile LONG snd_update_fence;
double msecPerRawTimerTick;
extern "C"
{
	int g_snd_init;
	SndCommand *g_snd_commandFreeList;
	unsigned int g_snd_commandInUse;
	bool g_snd_command_process_flag;
	unsigned int g_snd_frameCommandCount;
	unsigned int g_snd_commandPumpUsec;
	unsigned int g_snd_frameUsec;
}

struct WorkerState
{
	SndCommandQueue *queue;
	SndCommand **head;
	unsigned int *used;
	bool *process;
	unsigned int *commands, *pump, *frame;
	int *init;
	volatile LONG *fence;
	double *tick;
};
static WorkerState host = {&store_sndCommandQueue, &g_snd_commandFreeList, &g_snd_commandInUse,
                           &g_snd_command_process_flag, &g_snd_frameCommandCount, &g_snd_commandPumpUsec,
                           &g_snd_frameUsec, &g_snd_init, &snd_update_fence, &msecPerRawTimerTick};
static WorkerState *state;
static SndCommand nodes[34];
static bool stop;
static int input;
struct Result
{
	unsigned int count, order[48], times, used, commands, pump, frame;
	int fence, result;
	SndCommand *head, *links[34];
	SndCommandQueue queue;
};
static Result trace;

void SND_CommandProcess(const SndCommand *cmd)
{
	trace.order[trace.count++] = 0x10000 + state->queue->command_q_tail * 64 + (cmd - nodes);
	if (stop)
		*state->process = false;
}
extern "C" MS void process_hook(const SndCommand *cmd) { SND_CommandProcess(cmd); }

void SNDL_Update()
{
	trace.order[trace.count++] = 0x20000 + *state->commands;
}
extern "C" MS void update_hook() { SNDL_Update(); }

void jqFreeBatchData(void *data)
{
	trace.order[trace.count++] = 0x30000 + (data == &input) + *state->fence * 2;
}
extern "C" MS void free_hook(void *data) { jqFreeBatchData(data); }

extern "C" BOOL QueryPerformanceCounter(LARGE_INTEGER *counter)
{
	trace.order[trace.count++] = 0x40000;
	counter->QuadPart = 1000 + trace.times++ * 93;
	return TRUE;
}
extern "C" MS BOOL timer_hook(LARGE_INTEGER *counter) { return QueryPerformanceCounter(counter); }

extern "C" int compare_worker(WorkerState *original, void *entry, unsigned int n, unsigned int tail, unsigned int flags)
{
	jqBatch batch = {};
	jqWorkerCmd command = {nullptr, flags & 1 ? 0xD1u : 0xD0u};
	jqWorkerCmd *worker = &command;
	std::memcpy(batch.ParamData, &worker, sizeof(worker));
	batch.Input = &input;
	Result expected = {};
	for (int side = 0; side < 2; ++side)
	{
		state = side ? &host : original;
		stop = flags & 2;
		*state->process = flags & 4;
		*state->init = flags & 8;
		*state->tick = 0.0001;
		*state->fence = 1;
		*state->commands = *state->pump = *state->frame = 0xFFFFFFFF;
		*state->used = n;
		*state->head = &nodes[33];
		SndCommandQueue &queue = *state->queue;
		queue = {};
		queue.command_q_tail = tail;
		queue.command_q_head = (tail + n) % COMMAND_QUEUE_SIZE;
		for (SndCommand &node : nodes)
			node.next = nullptr;
		for (unsigned int i = 0; i < n; ++i)
			queue.command_q[(tail + i) % COMMAND_QUEUE_SIZE] = &nodes[i];

		trace = {};
		trace.result = side ? updatesound_workerCallback(&batch) : reinterpret_cast<int (MS *)(jqBatch *)>(entry)(&batch);
		trace.head = *state->head;
		trace.queue = queue;
		trace.used = *state->used;
		trace.commands = *state->commands;
		trace.pump = *state->pump;
		trace.frame = *state->frame;
		trace.fence = *state->fence;
		for (int i = 0; i < 34; ++i)
			trace.links[i] = nodes[i].next;
		if (!side)
			expected = trace;
	}
	return std::memcmp(&expected, &trace, sizeof(Result));
}
