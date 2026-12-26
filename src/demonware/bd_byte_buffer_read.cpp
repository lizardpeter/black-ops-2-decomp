// bdCore/bdContainers/bdByteBuffer.cpp, Store builds
#define T6_SOURCE "demonware/bd_byte_buffer.cpp"
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void BdFree(void *);
extern "C" void BdBitBufferTypeToString(bdBitBufferDataType type, char *name, unsigned size);

namespace
{
constexpr char source[] =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdCore\bdContainers\bdByteBuffer.cpp)";
}

// 009BC990  (14080D750)
extern "C" bool BdByteBufferReadDataType(ByteBuffer *buffer, bdBitBufferDataType type)
{
	if (!buffer->typeChecked)
		return true;
	unsigned char actual = 0;
	if (!BdByteBufferRead(buffer, &actual, 1))
		return false;
	if (actual == type)
		return true;
	char expectedName[40], actualName[40];
	BdBitBufferTypeToString(type, expectedName, 40);
	BdBitBufferTypeToString(static_cast<bdBitBufferDataType>(actual), actualName, 40);
	BdPlatformLog(2, "err/", "core/bytebuffer", source, "bdByteBuffer::readDataType", 677,
	              "Expected: %s , read: %s ", expectedName, actualName);
	return false;
}

template <typename T>
static bool readValue(ByteBuffer *buffer, bdBitBufferDataType type, T *value)
{
	T v;
	if (!BdByteBufferReadDataType(buffer, type) || !BdByteBufferRead(buffer, &v, sizeof(v)))
		return false;
	*value = v;
	return true;
}

// 009BCCE0  (14080D680)
extern "C" bool BdByteBufferReadBool(ByteBuffer *buffer, bool *value)
{
	unsigned char v;
	if (!readValue(buffer, BD_BB_BOOL_TYPE, &v))
		return false;
	*value = v != 0;
	return true;
}

// 009BD300  (14080DC70)
extern "C" bool BdByteBufferReadUByte8(ByteBuffer *buffer, unsigned char *value)
{
	return readValue(buffer, BD_BB_UNSIGNED_CHAR8_TYPE, value);
}

// 009BCD20  (14080DD40)
extern "C" bool BdByteBufferReadUInt16(ByteBuffer *buffer, unsigned short *value)
{
	return readValue(buffer, BD_BB_UNSIGNED_INTEGER16_TYPE, value);
}

// 009BCDC0  (14080DE10)
extern "C" bool BdByteBufferReadUInt32(ByteBuffer *buffer, unsigned *value)
{
	return readValue(buffer, BD_BB_UNSIGNED_INTEGER32_TYPE, value);
}

// 009BCE70  (14080DEE0)
extern "C" bool BdByteBufferReadUInt64(ByteBuffer *buffer, unsigned long long *value)
{
	return readValue(buffer, BD_BB_UNSIGNED_INTEGER64_TYPE, value);
}

// 009BCD70  (14080D9A0)
extern "C" bool BdByteBufferReadInt32(ByteBuffer *buffer, int *value)
{
	return readValue(buffer, BD_BB_SIGNED_INTEGER32_TYPE, value);
}

// 009BCE10  (14080DA70)
extern "C" bool BdByteBufferReadInt64(ByteBuffer *buffer, long long *value)
{
	return readValue(buffer, BD_BB_SIGNED_INTEGER64_TYPE, value);
}

// 009BCED0  (14080D8D0)
extern "C" bool BdByteBufferReadFloat32(ByteBuffer *buffer, float *value)
{
	return readValue(buffer, BD_BB_FLOAT32_TYPE, value);
}

// 009BCF20  (14080DB40)
extern "C" bool BdByteBufferReadString(ByteBuffer *buffer, char *out, unsigned size)
{
	bool ok = BdByteBufferReadDataType(buffer, BD_BB_SIGNED_CHAR8_STRING_TYPE);
	if (ok && out)
	{
		for (unsigned i = 0;; ++i)
		{
			char c = 0;
			ok = BdByteBufferRead(buffer, &c, 1) != 0;
			if (i < size)
				out[i] = c;
			if (!ok || !c)
				break;
		}
		if (size)
			out[size - 1] = 0;
	}
	return ok;
}

// 009BCF80  (14080D5A0)
extern "C" bool BdByteBufferReadBlob(ByteBuffer *buffer, unsigned char *out, unsigned *size)
{
	if (!BdByteBufferReadDataType(buffer, BD_BB_BLOB_TYPE))
		return false;
	unsigned length = 0;
	bool ok = BdByteBufferReadUInt32(buffer, &length);
	if (ok && out)
	{
		ok = BdByteBufferRead(buffer, out, *size < length ? *size : length) != 0;
		if (*size < length)  // B0564: unread bytes remain at the cursor.
			BdPlatformLog(1, "warn/", "core/bytebuffer", source, "bdByteBuffer::readBlob", 568,
			              "Reading BLOB (%u bytes) buffer too small (%u bytes).", length, *size);
	}
	*size = length;
	return ok;
}

// 009BD010  (14080D3B0)
extern "C" bool BdByteBufferReadAndAllocateBlob(ByteBuffer *buffer, unsigned char **out, unsigned *size)
{
	unsigned length = 0;
	unsigned char *data = nullptr;
	if (BdByteBufferReadDataType(buffer, BD_BB_BLOB_TYPE) && BdByteBufferReadUInt32(buffer, &length))
	{
		data = static_cast<unsigned char *>(BdAllocate(length));
		if (!data || BdByteBufferRead(buffer, data, length))  // B0565: a failed allocation is reported as success.
		{
			*out = data;
			*size = length;
			return true;
		}
	}
	BdFree(data);
	return false;
}

// 009BD3C0  (14080D460)
extern "C" bool BdByteBufferReadArrayStart(ByteBuffer *buffer, unsigned char type, unsigned *count)
{
	buffer->typeCheckedCopy = buffer->typeChecked;
	buffer->typeChecked = false;
	unsigned char header;
	if (!BdByteBufferReadUByte8(buffer, &header))
	{
		BdPlatformLog(1, "warn/", "warn", source, "bdByteBuffer::readArrayStart", 107,
		              "readArrayStart: No array %d\n", unsigned(type));
		*count = 0;
		return false;
	}
	if (header - 100 != type)
	{
		BdPlatformLog(2, "err/", "err", source, "bdByteBuffer::readArrayStart", 114,
		              "readArrayStart: Expected type %d but read type %d\n", unsigned(type), unsigned(header));
		return false;
	}
	unsigned bytes;  // B0566: neither the size field's tag nor the byte count is validated.
	return BdByteBufferReadUByte8(buffer, &header) && BdByteBufferReadUInt32(buffer, &bytes) &&
	       BdByteBufferReadUInt32(buffer, count);
}
#endif
