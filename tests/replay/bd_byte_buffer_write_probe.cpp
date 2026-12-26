#include "demonware/bd_byte_buffer_store.h"
#include <stdio.h>
#include <string.h>

#define MS __attribute__((ms_abi))
static char *logText;
extern "C" void BdPlatformLog(int level, const char *prefix, const char *kind, const char *source, const char *method,
                              int line, const char *message, ...)
{
	snprintf(logText, 300, "%d %s %s %s %s %d %s", level, prefix, kind, source, method, line, message);
}

extern "C" MS void Warning(int level, const char *prefix, const char *kind, const char *source, const char *method,
                           int line, const char *message)
{
	BdPlatformLog(level, prefix, kind, source, method, line, message);
}

extern "C" MS void *Move(void *dst, const void *src, size_t n) { return memmove(dst, src, n); }
extern "C" MS const void *Find(const void *s, int c, size_t n) { return memchr(s, c, n); }

template <typename R, typename... Args>
static R call(void *original, R (*ours)(Args...), Args... args)
{
	if (original)
		return reinterpret_cast<R (MS *)(Args...)>(original)(args...);
	return ours(args...);
}

extern "C" int RunWrite(void *fn, unsigned op, ByteBuffer *buffer, unsigned long long bits, const void *input,
                        unsigned length, unsigned *next, char *message)
{
	logText = message;
	auto *b = &buffer->reference;
	const unsigned value = unsigned(bits);
	float real;
	memcpy(&real, &value, 4);
	switch (op)
	{
	case 0: return call(fn, BdBytePackerAppendBuffer, buffer->data, buffer->size, value, next, input, length);
	case 1: return call(fn, BdByteBufferWrite, b, input, length);
	case 2: return call(fn, BdByteBufferWriteDataType, b, static_cast<bdBitBufferDataType>(value));
	case 3: return call(fn, BdByteBufferWriteNAN, b);
	case 4: return call(fn, BdByteBufferWriteNoType, b);
	case 5: return call(fn, BdByteBufferWriteBool, b, bool(value));
	case 6: return call(fn, BdByteBufferWriteUByte8, b, static_cast<unsigned char>(value));
	case 7: return call(fn, BdByteBufferWriteUInt16, b, static_cast<unsigned short>(value));
	case 8: return call(fn, BdByteBufferWriteUInt32, b, value);
	case 9: return call(fn, BdByteBufferWriteUInt64, b, bits);
	case 10: return call(fn, BdByteBufferWriteInt32, b, int(value));
	case 11: return call(fn, BdByteBufferWriteInt64, b, static_cast<long long>(bits));
	case 12: return call(fn, BdByteBufferWriteFloat32, b, real);
	case 13: return call(fn, BdByteBufferWriteBlob, b, input, length);
	case 14: return call(fn, BdByteBufferWriteString, b, static_cast<const char *>(input), length);
	case 15: return call(fn, BdByteBufferWriteArrayStart, b, static_cast<unsigned char>(value), length, 4u);
	case 16: call(fn, BdByteBufferArrayEnd, b); return 0;
	}
	return -1;
}
