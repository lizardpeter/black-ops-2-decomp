// bdCore/bdContainers/bdByteBuffer.cpp, Store builds.
#pragma once
#include "demonware/bd_remote_task.h"

enum bdBitBufferDataType : int
{
	BD_BB_NO_TYPE = 0,
	BD_BB_BOOL_TYPE = 1,
	BD_BB_SIGNED_CHAR8_TYPE = 2,
	BD_BB_UNSIGNED_CHAR8_TYPE = 3,
	BD_BB_WCHAR16_TYPE = 4,
	BD_BB_SIGNED_INTEGER16_TYPE = 5,
	BD_BB_UNSIGNED_INTEGER16_TYPE = 6,
	BD_BB_SIGNED_INTEGER32_TYPE = 7,
	BD_BB_UNSIGNED_INTEGER32_TYPE = 8,
	BD_BB_SIGNED_INTEGER64_TYPE = 9,
	BD_BB_UNSIGNED_INTEGER64_TYPE = 10,
	BD_BB_RANGED_SIGNED_INTEGER32_TYPE = 11,
	BD_BB_RANGED_UNSIGNED_INTEGER32_TYPE = 12,
	BD_BB_FLOAT32_TYPE = 13,
	BD_BB_FLOAT64_TYPE = 14,
	BD_BB_RANGED_FLOAT32_TYPE = 15,
	BD_BB_SIGNED_CHAR8_STRING_TYPE = 16,
	BD_BB_UNSIGNED_CHAR8_STRING_TYPE = 17,
	BD_BB_MBSTRING_TYPE = 18,
	BD_BB_BLOB_TYPE = 19,
	BD_BB_NAN_TYPE = 20,
	BD_BB_FULL_TYPE = 21,
	BD_BB_MAX_TYPE = 32,
};

extern "C" void BdDestroyReferencable(BdReferencable *reference);
extern "C" BdReferencable *BdDeleteReferencable(BdReferencable *reference, unsigned flags);
extern "C" void BdDestroyByteBuffer(ByteBuffer *buffer);
extern "C" ByteBuffer *BdDeleteByteBuffer(ByteBuffer *buffer, unsigned flags);
extern "C" void BdByteBufferAllocateBuffer(ByteBuffer *buffer);
extern "C" unsigned BdByteBufferGetDataSize(const ByteBuffer *buffer);

extern "C" void BdBitBufferTypeToString(bdBitBufferDataType type, char *name, __SIZE_TYPE__ size);

extern "C" bool BdBytePackerAppendBuffer(unsigned char *, unsigned, unsigned, unsigned *, const void *, unsigned);
extern "C" bool BdByteBufferWrite(BdReferencable *, const void *, unsigned);
extern "C" bool BdByteBufferWriteDataType(BdReferencable *, bdBitBufferDataType);
extern "C" bool BdByteBufferWriteNAN(BdReferencable *);
extern "C" bool BdByteBufferWriteNoType(BdReferencable *);
extern "C" bool BdByteBufferWriteBool(BdReferencable *, bool);
extern "C" bool BdByteBufferWriteUByte8(BdReferencable *, unsigned char);
extern "C" bool BdByteBufferWriteUInt16(BdReferencable *, unsigned short);
extern "C" bool BdByteBufferWriteUInt32(BdReferencable *, unsigned);
extern "C" bool BdByteBufferWriteUInt64(BdReferencable *, unsigned long long);
extern "C" bool BdByteBufferWriteInt32(BdReferencable *, int);
extern "C" bool BdByteBufferWriteInt64(BdReferencable *, long long);
extern "C" bool BdByteBufferWriteFloat32(BdReferencable *, float);
extern "C" bool BdByteBufferWriteBlob(BdReferencable *, const void *, unsigned);
extern "C" bool BdByteBufferWriteString(BdReferencable *, const char *, unsigned);
extern "C" bool BdByteBufferWriteArrayStart(BdReferencable *, unsigned char, unsigned, unsigned);
extern "C" void BdByteBufferArrayEnd(BdReferencable *);

extern "C" unsigned char BdByteBufferRead(ByteBuffer *, void *, unsigned);
extern "C" bool BdByteBufferReadDataType(ByteBuffer *, bdBitBufferDataType);
extern "C" bool BdByteBufferReadBool(ByteBuffer *, bool *);
extern "C" bool BdByteBufferReadUByte8(ByteBuffer *, unsigned char *);
extern "C" bool BdByteBufferReadUInt16(ByteBuffer *, unsigned short *);
extern "C" bool BdByteBufferReadUInt64(ByteBuffer *, unsigned long long *);
extern "C" bool BdByteBufferReadInt32(ByteBuffer *, int *);
extern "C" bool BdByteBufferReadInt64(ByteBuffer *, long long *);
extern "C" bool BdByteBufferReadFloat32(ByteBuffer *, float *);
extern "C" bool BdByteBufferReadBlob(ByteBuffer *, unsigned char *, unsigned *);
extern "C" bool BdByteBufferReadAndAllocateBlob(ByteBuffer *, unsigned char **, unsigned *);
extern "C" bool BdByteBufferReadString(ByteBuffer *, char *, unsigned);
extern "C" bool BdByteBufferReadArrayStart(ByteBuffer *, unsigned char, unsigned *);
