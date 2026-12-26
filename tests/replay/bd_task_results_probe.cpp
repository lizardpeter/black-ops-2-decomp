#include "demonware/bd_task_results.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#define MS __attribute__((ms_abi))

namespace
{
using U64 = unsigned long long;
struct Result
{
	U64 transaction;
	U64 timer;
	unsigned error, count, total, status, state, hasReply, refs, destroyed, clockCalls, logCalls;
	int bandwidthError, bandwidthStatus;
	float bandwidth;
	unsigned uploadOffset;
	char log[256];
};
Result *out;
float elapsed;

void Destroy(BdReferencable *ref, unsigned flags) { out->destroyed = flags; }
void MS DestroyOriginal(BdReferencable *ref, unsigned flags) { Destroy(ref, flags); }

void MS LogOriginal(int level, const char *channel, const char *area, const char *path, const char *name, int line,
                    const char *format, double seconds)
{
	++out->logCalls;
	std::snprintf(out->log, sizeof(out->log), "%d %s %s %s %s %d %s %a", level, channel, area, path, name, line,
	                   format, seconds);
}
}

extern "C" void BdPlatformLog(int level, const char *channel, const char *area, const char *path, const char *name,
                              int line, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	LogOriginal(level, channel, area, path, name, line, format, va_arg(args, double));
	va_end(args);
}

extern "C" float BdStopwatchElapsed(const U64 *start)
{
	out->timer = *start;
	++out->clockCalls;
	return elapsed;
}

extern "C" float MS ClockOriginal(const U64 *start) { return BdStopwatchElapsed(start); }
extern "C" void *LogHook() { return (void *)LogOriginal; }
extern "C" unsigned ResultSize() { return sizeof(Result); }

extern "C" void RunTaskResults(void **original, const unsigned char *data, unsigned state, unsigned refs, float timeout,
                               float now, Result *result)
{
	out = result;
	std::memset(out, 0, sizeof(*out));
	elapsed = now;
	void *destroy = original ? (void *)DestroyOriginal : (void *)Destroy;
	BdReferencable reply = {&destroy, refs};
	RemoteTask task;
	bdBandwidthTestClient client;
	std::memcpy(&task, data, sizeof(task));
	std::memcpy(&client, data + sizeof(task), sizeof(client));
	task.state = state;
	task.timeout = timeout;
	task.reply = refs ? &reply : nullptr;

	using TaskWord = unsigned (MS *)(const RemoteTask *);
	using ClientWord = int (MS *)(const bdBandwidthTestClient *);
	out->error = original ? TaskWord(original[0])(&task) : bdRemoteTask_getErrorCode(&task);
	out->count = original ? TaskWord(original[1])(&task) : bdRemoteTask_getNumResults(&task);
	out->total = original ? TaskWord(original[2])(&task) : bdRemoteTask_getTotalNumResults(&task);
	out->transaction = original ? ((U64 (MS *)(const RemoteTask *))original[3])(&task) : bdRemoteTask_getTransactionID(&task);
	out->status = original ? ((unsigned (MS *)(RemoteTask *))original[4])(&task) : bdRemoteTask_getStatus(&task);
	out->state = task.state;
	out->hasReply = task.reply != nullptr;
	out->refs = reply.count;
	out->bandwidthError = original ? ClientWord(original[5])(&client) : bdBandwidthTestClient_getErrorCode(&client);
	out->bandwidthStatus = original ? ClientWord(original[6])(&client) : bdBandwidthTestClient_getStatus(&client);
	const auto *upload = original ? ((const bdBandwidthTestResults *(MS *)(const bdBandwidthTestClient *))original[7])(&client)
	                              : bdBandwidthTestClient_getUploadResults(&client);
	out->uploadOffset = (const unsigned char *)upload - (const unsigned char *)&client;
	out->bandwidth = original ? ((float (MS *)(const bdBandwidthTestResults *))original[8])(upload)
	                          : bdBandwidthTestResults_getBandwidth(upload);
}
