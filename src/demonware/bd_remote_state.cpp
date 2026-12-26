// bdRemoteTask state transitions and the two reply formats.
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"

extern "C" void BdFree(void *);
extern "C" void *BdRemoteTaskVtable[];
extern "C" unsigned long long BdClockMicroseconds();

namespace
{
constexpr char source[] =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdRemoteTaskManager\bdRemoteTask.cpp)";
constexpr unsigned asynchronousError = 200;

void Deserialize(RemoteTask *task, BdReferencable *reply)
{
	using Reader = bool (*)(RemoteTask *, BdReferencable **);
	auto read = reinterpret_cast<Reader>(task->reference.vtable[4]);
	if (reply)
		++reply->count;
	// B1403 and B1404. The retail handlers mark the task done even when the reader fails.
	read(task, &reply);
}
}

extern "C" RemoteTask *BdConstructRemoteTask(RemoteTask *task)
{
	task->reference.count = 0;
	task->reference.vtable = BdRemoteTaskVtable;
	task->timer = 0;
	task->timeout = 0;
	task->state = 0;
	task->reply = nullptr;
	task->result = nullptr;
	task->resultList = nullptr;
	task->numResults = 0;
	task->maxNumResults = 0;
	task->totalNumResults = 0;
	task->transaction = 0;
	task->errorCode = 0;
	task->resultProcessor = nullptr;
	return task;
}

extern "C" RemoteTask *BdDeleteRemoteTask(RemoteTask *task, unsigned flags)
{
	task->reference.vtable = BdRemoteTaskVtable;
	ReleaseOwned(task->reply);
	BdDestroyReferencable(&task->reference);
	if ((flags & 1) && !(flags & 4))
		BdFree(task);
	return task;
}

extern "C" void BdStopwatchStart(unsigned long long *timer)
{
	*timer = BdClockMicroseconds();
}

extern "C" void BdRemoteTaskStart(RemoteTask *task, float timeout)
{
	BdStopwatchStart(&task->timer);
	task->timeout = timeout;
	task->state = 1;
	ReleaseOwned(task->reply);
	task->reply = nullptr;
}

extern "C" void BdRemoteTaskCancelTask(RemoteTask *task)
{
	task->state = 5;
}

extern "C" BdReferencable **BdRemoteTaskGetByteResults(const RemoteTask *task, BdReferencable **out)
{
	*out = task->reply;
	if (*out)
		++(*out)->count;
	return out;
}

#ifndef T6_STORE_SP
extern "C" void BdRemoteTaskSetTaskResultList(RemoteTask *task, TaskResult **list, unsigned count)
{
	task->resultList = list;
	task->maxNumResults = count;
}
#endif

extern "C" void BdRemoteTaskHandleTaskReply(RemoteTask *task, BdReferencable **reply)
{
	constexpr char method[] = "bdRemoteTask::handleTaskReply";
	unsigned error = 4;
	bool ok = BdByteBufferReadUInt64(reinterpret_cast<ByteBuffer *>(*reply), &task->transaction);
	if (ok)
	{
		BdPlatformLog(0, "info/", "remote task", source, method, 134,
		              "Received task reply (transaction ID: %I64u).", task->transaction);
		ok = BdByteBufferReadUInt32(reinterpret_cast<ByteBuffer *>(*reply), &error);
	}
	if (!ok)
	{
		task->errorCode = 4;
		task->state = 3;
		BdPlatformLog(2, "err/", "remote task", source, method, 168,
		              "Failed to deserialize task result!");
	}
	else if (!error)
	{
		task->errorCode = 0;
		unsigned char taskId;
		if (BdByteBufferReadUByte8(reinterpret_cast<ByteBuffer *>(*reply), &taskId))
			Deserialize(task, *reply);
		task->state = 2;
	}
	else if (error != asynchronousError)
	{
		task->errorCode = error;
		task->state = 3;
	}
	ReleaseOwned(*reply);
}

extern "C" void BdRemoteTaskHandleAsyncTaskReply(RemoteTask *task, BdReferencable **reply)
{
	constexpr char method[] = "bdRemoteTask::handleAsyncTaskReply";
	BdPlatformLog(0, "info/", "remote task", source, method, 177,
	              "Received asynchronous task reply (transaction ID: %I64u).", task->transaction);
	unsigned error;
	if (!BdByteBufferReadUInt32(reinterpret_cast<ByteBuffer *>(*reply), &error))
	{
		task->state = 3;
		task->errorCode = 4;
		BdPlatformLog(2, "err/", "remote task", source, method, 215,
		              "Failed to deserialize asynchronous task result (transaction ID: %I64u)!", task->transaction);
	}
	else if (!error)
	{
		task->errorCode = 0;
		Deserialize(task, *reply);
		task->state = 2;
	}
	else
	{
		task->state = 3;
		if (error == asynchronousError)
		{
			task->errorCode = 4;
			BdPlatformLog(2, "err/", "remote task", source, method, 196,
			              "Received BD_ASYNCHRONOUS_ERROR in asynchronous reply (transaction ID: %I64u).  This should never happen!",
			              task->transaction);
		}
		else
			task->errorCode = error;
	}
	ReleaseOwned(*reply);
}
#endif
