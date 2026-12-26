// Store: the bdRemoteTask and bandwidth test accessors used by the game's online tasks.
#ifdef T6_STORE
#include "demonware/bd_task_results.h"

extern "C" float BdStopwatchElapsed(const unsigned long long *start);

unsigned bdRemoteTask_getErrorCode(const RemoteTask *task) { return task->errorCode; }
unsigned bdRemoteTask_getNumResults(const RemoteTask *task) { return task->numResults; }
unsigned bdRemoteTask_getTotalNumResults(const RemoteTask *task) { return task->totalNumResults; }
unsigned long long bdRemoteTask_getTransactionID(const RemoteTask *task) { return task->transaction; }

// 1407EBC80. Polling a pending task can end it and drop the reference even if another owner keeps the reply.
unsigned bdRemoteTask_getStatus(RemoteTask *task)
{
	enum { BD_PENDING = 1, BD_TIMED_OUT = 4 };
	if (task->state == BD_PENDING && task->timeout > 0.0f && BdStopwatchElapsed(&task->timer) >= task->timeout)
	{
		task->state = BD_TIMED_OUT;
		if (task->reply)
			task->reply->release();
		task->reply = nullptr;
		BdPlatformLog(0, "info/", "remote task",
		              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdRemoteTaskManager\bdRemoteTask.cpp)",
		              "bdRemoteTask::getStatus", 48, "Remote task timed out after %.3fs.", task->timeout);
	}
	return task->state;
}

int bdBandwidthTestClient_getErrorCode(const bdBandwidthTestClient *client) { return client->m_error; }
int bdBandwidthTestClient_getStatus(const bdBandwidthTestClient *client) { return client->m_testStatus; }

const bdBandwidthTestResults *bdBandwidthTestClient_getUploadResults(const bdBandwidthTestClient *client)
{
	return &client->m_uploadResults;
}

// 140803070. B0425: the bit count wraps at 32 bits and the result is in units of 1024 bits per second.
float bdBandwidthTestResults_getBandwidth(const bdBandwidthTestResults *results)
{
	const unsigned ms = results->m_receivePeriodMs > 1 ? results->m_receivePeriodMs : 1;
	return (float)(results->m_bytesReceived * 8u) / ((float)ms / 1000.0f) * (1.0f / 1024.0f);
}
#endif
