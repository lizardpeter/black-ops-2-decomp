#include "demonware/bd_byte_buffer_store.h"
#include <stdio.h>

#define MS __attribute__((ms_abi))
extern "C"
{
	void *BdReferencableVtable[1];
	void *BdByteBufferVtable[2];
}

struct Result
{
	unsigned returned;
	unsigned allocationCount;
	unsigned long long size;
	unsigned frees;
	char log[280];
};

static ByteBuffer *object;
static void *allocated;
static void **baseTable;
static void **bufferTable;
static Result *trace;

extern "C" void *BdAllocate(size_t size)
{
	++trace->allocationCount;
	trace->size = size;
	return allocated;
}

extern "C" void BdFree(void *p)
{
	const unsigned kind = p == object ? 1 : p == object->data ? 2 : 3;
	void **table = object->reference.vtable;
	const unsigned state = table == baseTable ? 4 : table == bufferTable ? 8 : 12;
	trace->frees = (trace->frees << 4) | (state + kind);
}

extern "C" void BdPlatformLog(int level, const char *prefix, const char *category, const char *file,
                              const char *method, int line, const char *message, ...)
{
	snprintf(trace->log, sizeof(trace->log), "%d %s %s %s %s %d %s", level, prefix, category, file, method, line, message);
}

extern "C" MS void *Allocate(size_t size) { return BdAllocate(size); }
extern "C" MS void Free(void *p) { BdFree(p); }
extern "C" MS void Warn(int level, const char *prefix, const char *category, const char *file,
                        const char *method, int line, const char *message)
{
	BdPlatformLog(level, prefix, category, file, method, line, message);
}

template <typename R, typename... Args>
static R run(void *fn, R (*ours)(Args...), Args... args)
{
	return fn ? reinterpret_cast<R(MS *)(Args...)>(fn)(args...) : ours(args...);
}

extern "C" void Lifetime(void *fn, unsigned which, unsigned flags, ByteBuffer *buffer, void *allocation,
                         void **originalBase, void **originalBuffer, Result *result)
{
	trace = result;
	allocated = allocation;
	object = buffer;
	baseTable = fn ? originalBase : BdReferencableVtable;
	bufferTable = fn ? originalBuffer : BdByteBufferVtable;
	switch (which)
	{
	case 0:
		run(fn, BdDestroyReferencable, &buffer->reference);
		break;
	case 1:
		result->returned = run(fn, BdDeleteReferencable, &buffer->reference, flags) == &buffer->reference;
		break;
	case 2:
		run(fn, BdDestroyByteBuffer, buffer);
		break;
	case 3:
		result->returned = run(fn, BdDeleteByteBuffer, buffer, flags) == buffer;
		break;
	case 4:
		run(fn, BdByteBufferAllocateBuffer, buffer);
		break;
	case 5:
		result->returned = run(fn, BdByteBufferGetDataSize, static_cast<const ByteBuffer *>(buffer));
		break;
	}
	if (buffer->reference.vtable == baseTable)
		buffer->reference.vtable = originalBase;
	if (buffer->reference.vtable == bufferTable)
		buffer->reference.vtable = originalBuffer;
}
