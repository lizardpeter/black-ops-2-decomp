#pragma once
#include "demonware/bd_reference.h"

struct ByteArray
{
	unsigned char *data;
	unsigned capacity;
	unsigned size;
};

struct BitBuffer
{
	BdReferencable reference;
	ByteArray m_data;
	unsigned m_writePosition;
	unsigned m_maxWritePosition;
	unsigned m_readPosition;
	bool m_failedRead;
	bool m_typeChecked;
};

static_assert(__builtin_offsetof(BitBuffer, m_writePosition) == 0x20);
static_assert(__builtin_offsetof(BitBuffer, m_typeChecked) == 0x2d);
static_assert(sizeof(BitBuffer) == 0x30);

extern "C" BitBuffer *BdConstructBitBuffer(BitBuffer *, unsigned, bool);
extern "C" BitBuffer *BdConstructBitBufferFromData(BitBuffer *, const unsigned char *, unsigned, bool);
extern "C" bool BdBitBufferGetTypeCheck(const BitBuffer *);
