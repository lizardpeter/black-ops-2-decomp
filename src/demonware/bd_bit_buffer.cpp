// bdCore/bdContainers/bdBitBuffer.cpp, Store builds
#define T6_SOURCE "demonware/bd_bit_buffer.cpp"
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"
#include <string.h>

// bdBitBuffer::typeToString (PC server 009BDB30). The Store copy takes the full 64-bit capacity.
extern "C" void BdBitBufferTypeToString(bdBitBufferDataType type, char *name, size_t size)
{
	const char *const names[] = {
		"NoType", "Bool", "Char8", "UChar8", "WChar16", "Int16", "UInt16", "Int32", "UInt32",
		"Int64", "UInt64", "RangedInt32", "RangeUInt32", "Float32", "Float64", "RangeFloat32",
		"String", "String", "MultiByteString", "Blob", "NaN", "FullType", "Unknown Type",
	};
	if (!size || !name)
		return;
	// B0567: negative tags are reported as NoType. Only tags above FullType are unknown.
	const int index = type < BD_BB_NO_TYPE ? 0 : type > BD_BB_FULL_TYPE ? BD_BB_FULL_TYPE + 1 : int(type);
	const char *text = names[index];
	const size_t length = strlen(text);
	const size_t count = length < size ? length : size - 1;
	memcpy(name, text, count);
	name[count] = '\0';
}
#endif
