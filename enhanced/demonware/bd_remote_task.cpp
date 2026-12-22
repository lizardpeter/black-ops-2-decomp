// demonware/bd_remote_task.cpp, enhanced (P0112, B0202; Store MP and ZM): a reply never has more results than were asked for.
//
// The original reads no more results than there is room for, but keeps the count the server sent, and the game's
// callbacks (player counts, mail, stats, leaderboards) loop up to that count, past their arrays. The count is held to
// the task's own maximum before anything uses it. Everything else is src/demonware/bd_remote_task.cpp.
#ifdef T6_STORE
#include "demonware/bd_remote_task.h"

extern "C" bool BdRemoteTaskDeserializeReply(RemoteTask *task, BdReferencable **reply)
{
	constexpr char source[] =
		R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdRemoteTaskManager\bdRemoteTask.cpp)";
	auto *buffer = reinterpret_cast<ByteBuffer *>(*reply);
	bool ok = BdByteBufferReadUInt32(buffer, &task->numResults);
	// B0202: no more results than were asked for, which is as many as there is room for. The callbacks trust it.
	if ((task->result || task->resultList) && task->numResults > task->maxNumResults)
		task->numResults = task->maxNumResults;
	unsigned count = 0;
	if (ok && task->numResults)
	{
		ok = BdByteBufferReadUInt32(buffer, &task->totalNumResults);
		if (ok && task->result)
		{
			const unsigned size = task->result->vtable->sizeOf(task->result);
			auto *result = reinterpret_cast<unsigned char *>(task->result);
			count = task->numResults;
			for (unsigned i = 0; i < count; ++i, result += size)
				ReadTaskResult(reinterpret_cast<TaskResult *>(result), *reply);
		}
		else if (ok && task->resultList)
		{
			count = task->numResults;
			for (unsigned i = 0; i < count; ++i)
				ReadTaskResult(task->resultList[i], *reply);
			ReleaseOwned(*reply);
			return true;
		}
		else if (ok)
		{
			BdPlatformLog(1, "warn/", "remote task", source, "bdRemoteTask::deserializeTaskReply", 0x102,
			              "Received task result but have nowhere to deserialize to (transaction ID: %I64u).",
			              task->transaction);
			ReleaseOwned(*reply);
			return true;
		}
	}
	if (ok && task->resultProcessor)
		ok = task->resultProcessor->vtable->processResult(task->resultProcessor, task->result, count);
	if (!ok)
		BdPlatformLog(2, "err/", "remote task", source, "bdRemoteTask::deserializeTaskReply", 0x112,
		              "Failed to deserialize task results (transaction ID: %I64u)!", task->transaction);
	ReleaseOwned(*reply);
	return ok;
}
#endif
