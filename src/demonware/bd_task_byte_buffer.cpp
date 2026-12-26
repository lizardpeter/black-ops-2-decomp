// bdLobby/bdRemoteTaskManager/bdTaskByteBuffer.cpp
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"
#include <string.h>

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void BdFree(void *);
extern "C" void *BdTaskByteBufferVtable[];

namespace
{
constexpr unsigned maxHeaderSize = 14;

struct TaskByteBuffer
{
	ByteBuffer base;
	unsigned char *taskData;
	unsigned taskDataSize;
	unsigned validHeaderSize;
	unsigned paddingSize;
};
static_assert(__builtin_offsetof(TaskByteBuffer, taskData) == 0x38);
static_assert(__builtin_offsetof(TaskByteBuffer, taskDataSize) == 0x40);
static_assert(__builtin_offsetof(TaskByteBuffer, validHeaderSize) == 0x44);
static_assert(__builtin_offsetof(TaskByteBuffer, paddingSize) == 0x48);
static_assert(sizeof(TaskByteBuffer) == 0x50);

TaskByteBuffer *InitTaskBuffer(void *storage, bool typeChecked)
{
	auto *buffer = static_cast<TaskByteBuffer *>(storage);
	auto &base = buffer->base;
	base.reference.vtable = BdTaskByteBufferVtable;
	base.reference.count = 0;
	base.size = 0;
	base.data = nullptr;
	base.cursor = nullptr;
	base.writePtr = nullptr;
	base.typeChecked = typeChecked;
	base.typeCheckedCopy = typeChecked;
	base.allocatedData = false;
	buffer->taskData = nullptr;
	buffer->taskDataSize = 0;
	buffer->validHeaderSize = 0;
	buffer->paddingSize = 0;
	return buffer;
}
}

extern "C" void BdSetupTaskData(TaskByteBuffer *buffer, unsigned size)
{
	auto &base = buffer->base;
	if (size)
	{
		// Round the payload plus four bytes to an eight-byte boundary.
		// B0932: both the allocation size and the returned pointer are unchecked.
		buffer->paddingSize = (0u - size - 4) & 7;
		buffer->taskDataSize = size + maxHeaderSize + buffer->paddingSize;
		buffer->taskData = static_cast<unsigned char *>(BdAllocate(buffer->taskDataSize));
		base.data = reinterpret_cast<unsigned char *>(reinterpret_cast<__UINTPTR_TYPE__>(buffer->taskData) + maxHeaderSize);
		buffer->validHeaderSize = maxHeaderSize;
		base.size = size;
	}
	base.cursor = base.data;
	base.writePtr = base.data;
}

extern "C" BdReferencable *BdConstructTaskByteBuffer(void *storage, unsigned size, bool typeChecked)
{
	auto *buffer = InitTaskBuffer(storage, typeChecked);
	BdSetupTaskData(buffer, size);
	return &buffer->base.reference;
}

extern "C" BdReferencable *BdConstructTaskByteBufferFromData(void *storage, const void *data, unsigned size, bool typeChecked)
{
	auto *buffer = InitTaskBuffer(storage, typeChecked);
	if (data)
	{
		BdSetupTaskData(buffer, size);
		if (size)
			memcpy(buffer->base.data, data, size);
	}
	return &buffer->base.reference;
}

extern "C" TaskByteBuffer *BdDeleteTaskByteBuffer(TaskByteBuffer *buffer, unsigned flags)
{
	auto &base = buffer->base;
	base.reference.vtable = BdTaskByteBufferVtable;
	if (buffer->taskData)
		BdFree(buffer->taskData);
	buffer->taskData = nullptr;
	base.data = nullptr;
	base.cursor = nullptr;
	base.writePtr = nullptr;
	BdDestroyByteBuffer(&base);
	if ((flags & 1) && !(flags & 4))  // placement delete at 1400AE040 is empty
		BdFree(buffer);
	return buffer;
}

extern "C" void BdAllocateTaskBuffer(TaskByteBuffer *buffer)
{
	if (buffer->taskData)
	{
		BdPlatformLog(1, "warn/", "core/taskbytebuffer",
		              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdRemoteTaskManager\bdTaskByteBuffer.cpp)",
		              "bdTaskByteBuffer::allocateBuffer", 80, "Buffer already allocated.");
		return;
	}
	BdSetupTaskData(buffer, buffer->base.size);
}

extern "C" unsigned BdTaskBufferGetHeaderSize(const TaskByteBuffer *buffer)
{
	return buffer->validHeaderSize;
}

extern "C" unsigned char *BdTaskBufferGetHeaderStart(TaskByteBuffer *buffer)
{
	if (!buffer->taskData)
		return nullptr;
	return buffer->taskData + (maxHeaderSize - buffer->validHeaderSize);
}

extern "C" void BdTaskBufferSetHeaderSize(TaskByteBuffer *buffer, unsigned size)
{
	buffer->validHeaderSize = size < maxHeaderSize ? size : maxHeaderSize;
}
#endif
