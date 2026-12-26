#include "demonware/bd_byte_buffer_store.h"
#include <stdio.h>
#include <string.h>

#define MS __attribute__((ms_abi))
struct Result
{
	char message[300];
	unsigned tagTrace;
	unsigned allocated;
	unsigned freed;
	unsigned length;
	unsigned status;
	unsigned pointer;
	unsigned char output[32];
	unsigned char blob[32];
};
static_assert(sizeof(Result) == 388);
static Result *record;
static bool fail;

extern "C" void BdPlatformLog(int level, const char *prefix, const char *category, const char *file, const char *method,
                              int line, const char *message, ...)
{
	snprintf(record->message, sizeof(record->message), "%d %s %s %s %s %d %s", level, prefix, category, file,
	         method, line, message);
}

extern "C" void BdBitBufferTypeToString(bdBitBufferDataType type, char *name, unsigned size)
{
	record->tagTrace = (record->tagTrace << 8) + unsigned(type);
	snprintf(name, size, "Type %d", int(type));
}

extern "C" void *BdAllocate(size_t size)
{
	record->allocated = unsigned(size);
	return fail || size > sizeof(record->blob) ? nullptr : record->blob;
}

extern "C" void BdFree(void *value)
{
	record->freed = value == nullptr ? 1 : value == record->blob ? 2 : 3;
}

extern "C" MS void Warning(int level, const char *prefix, const char *category, const char *file, const char *method,
                           int line, const char *message)
{
	BdPlatformLog(level, prefix, category, file, method, line, message);
}
extern "C" MS void *Move(void *dst, const void *src, size_t n) { return memmove(dst, src, n); }
extern "C" MS void Type(bdBitBufferDataType t, char *s, unsigned n) { BdBitBufferTypeToString(t, s, n); }
extern "C" MS void *Allocate(size_t size) { return BdAllocate(size); }
extern "C" MS void Free(void *value) { BdFree(value); }

template <typename... Args>
static bool call(void *fn, bool (*ours)(Args...), Args... args)
{
	return fn ? reinterpret_cast<bool (MS *)(Args...)>(fn)(args...) : ours(args...);
}

template <typename T>
static bool scalar(void *fn, bool (*ours)(ByteBuffer *, T *), ByteBuffer *buffer)
{
	T value = {};
	const bool ok = call(fn, ours, buffer, &value);
	memcpy(record->output, &value, sizeof(value));
	return ok;
}

extern "C" void RunRead(void *fn, unsigned op, ByteBuffer *buffer, unsigned size, unsigned mode, Result *out)
{
	record = out;
	fail = mode == 2;
	memset(out->output, 0x7A, sizeof(out->output));
	out->length = size;
	unsigned char *blob = out->output;
	unsigned char *text = mode == 1 ? nullptr : out->output;
	switch (op)
	{
	case 0: out->status = call(fn, BdByteBufferReadDataType, buffer, BD_BB_UNSIGNED_INTEGER32_TYPE); break;
	case 1: out->status = scalar(fn, BdByteBufferReadBool, buffer); break;
	case 2: out->status = scalar(fn, BdByteBufferReadUByte8, buffer); break;
	case 3: out->status = scalar(fn, BdByteBufferReadUInt16, buffer); break;
	case 4: out->status = scalar(fn, BdByteBufferReadUInt32, buffer); break;
	case 5: out->status = scalar(fn, BdByteBufferReadUInt64, buffer); break;
	case 6: out->status = scalar(fn, BdByteBufferReadInt32, buffer); break;
	case 7: out->status = scalar(fn, BdByteBufferReadInt64, buffer); break;
	case 8: out->status = scalar(fn, BdByteBufferReadFloat32, buffer); break;
	case 9: out->status = call(fn, BdByteBufferReadBlob, buffer, text, &out->length); break;
	case 10: out->status = call(fn, BdByteBufferReadString, buffer, reinterpret_cast<char *>(text), size); break;
	case 11:
		out->status = call(fn, BdByteBufferReadAndAllocateBlob, buffer, &blob, &out->length);
		out->pointer = blob == nullptr ? 0 : blob == out->output ? 1 : blob == out->blob ? 2 : 3;
		break;
	case 12:
		out->status = call(fn, BdByteBufferReadArrayStart, buffer, static_cast<unsigned char>(8), &out->length);
		break;
	}
}
