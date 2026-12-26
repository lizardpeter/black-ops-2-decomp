// bdByteBuffer and bdBytePacker writes, Store builds. With no data allocated, write is a sizing pass.
#define T6_SOURCE "demonware/bd_byte_buffer.cpp"
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"
#include <string.h>

namespace
{
constexpr char source[] =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdCore\bdContainers\bdByteBuffer.cpp)";
}

// 009BD830  bdBytePacker::appendBuffer  (14080FA70)
extern "C" bool BdBytePackerAppendBuffer(unsigned char *destination, unsigned capacity, unsigned offset,
                                         unsigned *next, const void *sourceData, unsigned size)
{
	const unsigned end = offset + size;
	*next = end;
	if (!destination || !sourceData)
		return true;
	if (end > capacity)
		BdPlatformLog(1, "warn/", "byte packer",
		              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdCore\bdUtilities\bdBytePacker.cpp)",
		              "bdBytePacker::appendBuffer", 36, "Not enough room left to write %u bytes.", size);
	if (offset > capacity || end > capacity)
		return false;
	memmove(destination + offset, sourceData, size);
	return true;
}

// 009BC890  (14080DFB0)
extern "C" bool BdByteBufferWrite(BdReferencable *reference, const void *data, unsigned size)
{
	auto *buffer = reinterpret_cast<ByteBuffer *>(reference);
	if (!buffer->data)
	{
		buffer->size += size;
		return true;
	}
	const unsigned room = buffer->size - unsigned(buffer->writePtr - buffer->data);
	unsigned written;
	if (size > room || !BdBytePackerAppendBuffer(buffer->writePtr, room, 0, &written, data, size))
		return false;
	buffer->writePtr += written;
	return true;
}

// 009BC970  (14080E1F0)
extern "C" bool BdByteBufferWriteDataType(BdReferencable *buffer, bdBitBufferDataType type)
{
	const unsigned char tag = static_cast<unsigned char>(type);
	return !reinterpret_cast<ByteBuffer *>(buffer)->typeChecked || BdByteBufferWrite(buffer, &tag, 1);
}

// 009BCB40  (14080E4A0)
extern "C" bool BdByteBufferWriteNAN(BdReferencable *buffer)
{
	if (reinterpret_cast<ByteBuffer *>(buffer)->typeChecked)
		return BdByteBufferWriteDataType(buffer, BD_BB_NAN_TYPE);
	BdPlatformLog(2, "err/", "core/bytebuffer", source, "bdByteBuffer::writeNAN", 222,
	              "NaN types cannot be used on not type checked byte buffers");
	return false;
}

// 009BCB80  (14080E500)
extern "C" bool BdByteBufferWriteNoType(BdReferencable *buffer)
{
	if (reinterpret_cast<ByteBuffer *>(buffer)->typeChecked)
		return BdByteBufferWriteDataType(buffer, BD_BB_NO_TYPE);
	BdPlatformLog(2, "err/", "core/bytebuffer", source, "bdByteBuffer::writeNoType", 236,
	              "No type cannot be written to not type checked byte buffers");
	return false;
}

template <typename T>
static bool writeValue(BdReferencable *buffer, bdBitBufferDataType type, T value)
{
	return BdByteBufferWriteDataType(buffer, type) && BdByteBufferWrite(buffer, &value, sizeof(value));
}

// 009BD0C0  (14080E150)
extern "C" bool BdByteBufferWriteBool(BdReferencable *buffer, bool value)
{
	return writeValue(buffer, BD_BB_BOOL_TYPE, value);
}

// 009BD100  (14080E6B0)
extern "C" bool BdByteBufferWriteUByte8(BdReferencable *buffer, unsigned char value)
{
	return writeValue(buffer, BD_BB_UNSIGNED_CHAR8_TYPE, value);
}

// 009BCB00  (14080E750)
extern "C" bool BdByteBufferWriteUInt16(BdReferencable *buffer, unsigned short value)
{
	return writeValue(buffer, BD_BB_UNSIGNED_INTEGER16_TYPE, value);
}

// 009BD140  (14080E330)
extern "C" bool BdByteBufferWriteInt32(BdReferencable *buffer, int value)
{
	return value == 0x7FFFFFFF ? BdByteBufferWriteNAN(buffer) : writeValue(buffer, BD_BB_SIGNED_INTEGER32_TYPE, value);
}

// 009BD190  (14080E7F0)
extern "C" bool BdByteBufferWriteUInt32(BdReferencable *buffer, unsigned value)
{
	return value == ~0u ? BdByteBufferWriteNAN(buffer) : writeValue(buffer, BD_BB_UNSIGNED_INTEGER32_TYPE, value);
}

// 009BCBC0  (14080E3E0)
extern "C" bool BdByteBufferWriteInt64(BdReferencable *buffer, long long value)
{
	return value == 0x7FFFFFFFFFFFFFFFLL ? BdByteBufferWriteNAN(buffer) :
	                                      writeValue(buffer, BD_BB_SIGNED_INTEGER64_TYPE, value);
}

// 009BCC20  (14080E8A0)
extern "C" bool BdByteBufferWriteUInt64(BdReferencable *buffer, unsigned long long value)
{
	return value == ~0ULL ? BdByteBufferWriteNAN(buffer) : writeValue(buffer, BD_BB_UNSIGNED_INTEGER64_TYPE, value);
}

// 009BCC80  (14080E270)
extern "C" bool BdByteBufferWriteFloat32(BdReferencable *buffer, float value)
{
	// B0562: the sentinel is INT_MAX rounded to float. IEEE NaNs go through as values.
	return value == 2147483648.0f ? BdByteBufferWriteNAN(buffer) : writeValue(buffer, BD_BB_FLOAT32_TYPE, value);
}

// 009BD2B0  (14080E0E0)
extern "C" bool BdByteBufferWriteBlob(BdReferencable *buffer, const void *value, unsigned size)
{
	return BdByteBufferWriteDataType(buffer, BD_BB_BLOB_TYPE) && BdByteBufferWriteUInt32(buffer, size) &&
	       BdByteBufferWrite(buffer, value, size);
}

// 009BD1E0  (14080E560)
extern "C" bool BdByteBufferWriteString(BdReferencable *buffer, const char *value, unsigned maxLength)
{
	if (!value)
		return BdByteBufferWriteNAN(buffer);
	const bool header = BdByteBufferWriteDataType(buffer, BD_BB_SIGNED_CHAR8_STRING_TYPE);
	unsigned len = 0;
	while (len < maxLength && value[len])
		++len;
	if (len < maxLength)
		return header && BdByteBufferWrite(buffer, value, len + 1);
	BdPlatformLog(1, "warn/", "core/bytebuffer", source, "bdByteBuffer::writeString", 332,
	              "String was not null terminated. Data will be truncated.");
	const char terminator = 0;
	// B0563: with maxLength zero, the sizing pass adds UINT_MAX before the terminator.
	return header && BdByteBufferWrite(buffer, value, maxLength - 1) && BdByteBufferWrite(buffer, &terminator, 1);
}

// 009BD350  (14080E010)
extern "C" bool BdByteBufferWriteArrayStart(BdReferencable *reference, unsigned char type, unsigned count, unsigned size)
{
	auto *buffer = reinterpret_cast<ByteBuffer *>(reference);
	buffer->typeCheckedCopy = buffer->typeChecked;
	buffer->typeChecked = false;
	if (!BdByteBufferWriteUByte8(reference, type + 100))
		return false;
	buffer->typeChecked = true;
	const bool header = BdByteBufferWriteUInt32(reference, count * size);
	buffer->typeChecked = false;
	return header && BdByteBufferWriteUInt32(reference, count);
}

// 009BC8F0  readArrayEnd and writeArrayEnd were folded together (14080D450).
extern "C" void BdByteBufferArrayEnd(BdReferencable *reference)
{
	auto *buffer = reinterpret_cast<ByteBuffer *>(reference);
	buffer->typeChecked = buffer->typeCheckedCopy;
}
#endif
