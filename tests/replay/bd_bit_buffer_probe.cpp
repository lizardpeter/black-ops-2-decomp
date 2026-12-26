#include "demonware/bd_byte_buffer_store.h"
#include <string.h>

#define MS __attribute__((ms_abi))

extern "C" MS void *Copy(void *dst, const void *src, size_t size) { return memcpy(dst, src, size); }

extern "C" void Format(void *fn, bdBitBufferDataType type, char *dst, size_t size)
{
	if (fn)
		reinterpret_cast<void(MS *)(bdBitBufferDataType, char *, size_t)>(fn)(type, dst, size);
	else
		BdBitBufferTypeToString(type, dst, size);
}
