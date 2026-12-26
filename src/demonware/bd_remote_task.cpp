#ifdef T6_STORE
#include "demonware/bd_remote_task.h"
#include <string.h>

extern "C" void BdFree(void *);

namespace
{
struct TaskNode
{
	RemoteTask *task;
	TaskNode *next, *previous;
};

struct TaskQueue
{
	TaskNode *head, *tail;
	unsigned size;
};

struct AsyncEntry
{
	BdReferencable *value;
	unsigned long long key;
	AsyncEntry *next;
};

struct AsyncMap
{
	unsigned size, capacity;
	float loadFactor;
	unsigned threshold;
	AsyncEntry **buckets;
	unsigned char unknown18[8];
};

struct TaskManager
{
	void **vtable;
	TaskQueue pending;
	AsyncMap asyncTasks;
	AsyncMap asyncResults;
	BdReferencable *connection;
	bool encrypted;
	unsigned long long connectionId;
};

static_assert(sizeof(AsyncMap) == 0x20);
static_assert(__builtin_offsetof(TaskManager, connection) == 0x60);
static_assert(__builtin_offsetof(TaskManager, connectionId) == 0x70);
}

extern "C" bool BdBytePackerRemoveBuffer(const unsigned char *source, unsigned sourceSize, unsigned offset,
                                         unsigned *next, void *destination, unsigned size)
{
	const unsigned end = offset + size;
	*next = end;
	if (!destination || !source)
		return true;
	if (sourceSize < end)
	{
		BdPlatformLog(1, "warn/", "byte packer",
		              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdCore\bdUtilities\bdBytePacker.cpp)",
		              "bdBytePacker::removeBuffer", 106, "Not enough data left to read %u bytes.", size);
		return false;
	}
	if (offset > sourceSize)
		return false;
	memmove(destination, source + offset, size);
	return true;
}

extern "C" unsigned char BdByteBufferRead(ByteBuffer *buffer, void *destination, unsigned size)
{
	const auto available = buffer->size + static_cast<unsigned>(reinterpret_cast<__UINTPTR_TYPE__>(buffer->data)) -
		static_cast<unsigned>(reinterpret_cast<__UINTPTR_TYPE__>(buffer->cursor));
	if (size <= available)
	{
		unsigned next;
		const bool result = BdBytePackerRemoveBuffer(buffer->cursor, available, 0, &next, destination, size);
		buffer->cursor += size;
		return result;
	}
	BdPlatformLog(1, "warn/", "core/bytebuffer",
	              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdCore\bdContainers\bdByteBuffer.cpp)",
	              "bdByteBuffer::read", 368, "Could not read data from buffer. Insufficient data available.\n");
	return 0;
}

extern "C" void BdRemoteTaskAcceptReply(RemoteTask *task, BdReferencable **reply, unsigned long long transaction)
{
	task->state = 2;
	if (&task->reply != reply)
	{
		ReleaseOwned(task->reply);
		task->reply = *reply;
		if (task->reply)
			++task->reply->count;
	}
	task->transaction = transaction;
	ReleaseOwned(*reply);
}

// bdRemoteTask::deserializeTaskReply: how many results the server sent, how many it has in all, then the results. It
// reads no more of them than were asked for, but numResults stays what the server said, and the game's callbacks loop
// up to it: B0202.
extern "C" bool BdRemoteTaskDeserializeReply(RemoteTask *task, BdReferencable **reply)
{
	constexpr char source[] =
		R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdRemoteTaskManager\bdRemoteTask.cpp)";
	auto *buffer = reinterpret_cast<ByteBuffer *>(*reply);
	bool ok = BdByteBufferReadUInt32(buffer, &task->numResults);
	unsigned count = 0;
	if (ok && task->numResults)
	{
		ok = BdByteBufferReadUInt32(buffer, &task->totalNumResults);
		if (ok && task->result)
		{
			const unsigned size = task->result->vtable->sizeOf(task->result);
			auto *result = reinterpret_cast<unsigned char *>(task->result);
			count = task->numResults < task->maxNumResults ? task->numResults : task->maxNumResults;
			for (unsigned i = 0; i < count; ++i, result += size)
				ReadTaskResult(reinterpret_cast<TaskResult *>(result), *reply);
		}
		else if (ok && task->resultList)
		{
			count = task->numResults < task->maxNumResults ? task->numResults : task->maxNumResults;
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

extern "C" void BdPendingTaskPop(TaskQueue *queue)
{
	auto *node = queue->head;
	if (!node)
		return;
	queue->head = node->next;
	if (node == queue->tail)
		queue->tail = node->previous;
	else
		node->next->previous = node->previous;
	if (node->task && node->task->reference.release())
		node->task = nullptr;
	BdFree(node);
	--queue->size;
}

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void *BdRemoteTaskManagerVtable[];
extern "C" void BdClearReferenceList(void *);

extern "C" unsigned BdRoundUpPowerOfTwo(unsigned value)
{
	unsigned mask = value;
	for (unsigned shift = 1; shift < 32; shift *= 2)
		mask |= mask >> shift;
	const unsigned highest = mask & ~(mask >> 1);
	return value == highest ? highest : highest * 2;
}

namespace
{
void InitAsyncMap(AsyncMap &map)
{
	map.size = 0;
	map.capacity = BdRoundUpPowerOfTwo(4);
	map.loadFactor = 0.75f;
	map.threshold = static_cast<unsigned>(map.capacity * map.loadFactor);
	map.buckets = static_cast<AsyncEntry **>(BdAllocate(map.capacity * sizeof(AsyncEntry *)));
	memset(map.buckets, 0, map.capacity * sizeof(AsyncEntry *));
}
}

extern "C" TaskManager *BdConstructRemoteTaskManager(TaskManager *self, BdReferencable **connection, bool encrypted)
{
	self->vtable = BdRemoteTaskManagerVtable;
	self->pending.head = self->pending.tail = nullptr;
	self->pending.size = 0;
	InitAsyncMap(self->asyncTasks);
	InitAsyncMap(self->asyncResults);
	self->connection = *connection;
	if (self->connection)
		++self->connection->count;
	self->encrypted = encrypted;
	self->connectionId = 0;
	ReleaseOwned(*connection);
	return self;
}

extern "C" void BdClearAsyncResults(AsyncMap *map)
{
	for (unsigned i = 0; i < map->capacity; ++i)
	{
		auto *entry = map->buckets[i];
		while (entry)
		{
			auto *next = entry->next;
			ReleaseOwned(entry->value);
			BdFree(entry);
			entry = next;
		}
		map->buckets[i] = nullptr;
	}
	map->size = 0;
}

extern "C" void BdDestroyAsyncTasks(AsyncMap *map)
{
	BdClearAsyncResults(map);
	BdFree(map->buckets);
}

extern "C" TaskManager *BdDeleteRemoteTaskManager(TaskManager *self, unsigned flags)
{
	self->vtable = BdRemoteTaskManagerVtable;
	while (self->pending.size)
	{
		auto *task = self->pending.head->task;
		task->errorCode = 5;
		task->state = 3;
		BdPendingTaskPop(&self->pending);
	}
	ReleaseOwned(self->connection);
	BdClearAsyncResults(&self->asyncResults);
	BdFree(self->asyncResults.buckets);
	BdDestroyAsyncTasks(&self->asyncTasks);
	BdClearReferenceList(&self->pending);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" void BdRemoteTaskHandleReply(TaskManager *manager, BdReferencable **reply)
{
	constexpr char source[] =
		R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdRemoteTaskManager\bdRemoteTaskManager.cpp)";
	auto *task = manager->pending.head->task;
	if (task)
	{
		++task->reference.count;
		using Status = int (*)(RemoteTask *);
		if (reinterpret_cast<Status>(task->reference.vtable[1])(task) == 1)
		{
			unsigned long long transaction;
			const auto read = BdByteBufferRead(reinterpret_cast<ByteBuffer *>(*reply), &transaction, sizeof(transaction));
			if (read)
			{
				if (read != 1)
					transaction = 0;
				auto *ownedReply = *reply;
				if (ownedReply)
					++ownedReply->count;
				BdRemoteTaskAcceptReply(task, &ownedReply, transaction);
				BdPlatformLog(0, "info/", "lobby/remotetaskmanager", source, "bdRemoteTaskManager::handleTaskReply", 173,
				              "Received reply on\nconnection ID : %I64u\ntransaction ID: %I64u", manager->connectionId, transaction);
			}
			else
				BdPlatformLog(1, "warn/", "lobby/remotetaskmanager", source, "bdRemoteTaskManager::handleTaskReply", 177,
				              "Failed to retrieve transaction ID");
		}
	}
	BdPendingTaskPop(&manager->pending);
	if (task)
		task->reference.release();
	ReleaseOwned(*reply);
}
#endif
