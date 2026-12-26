// bdCore/bdContainers/bdBitBuffer.cpp. Bits are packed low bit first.
// The first bit indicates whether data type labels are present.
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"
#include "demonware/bd_bit_buffer_store.h"
#include <string.h>

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void BdFree(void *);
extern "C" void *BdBitBufferVtable[];

namespace
{
unsigned BytesForBits(unsigned bits)
{
	return (bits >> 3) + !!(bits & 7);
}

void Init(BitBuffer *self, unsigned capacity, bool checked)
{
	self->reference.count = 0;
	self->reference.vtable = BdBitBufferVtable;
	self->m_data.data = nullptr;
	self->m_data.capacity = capacity;
	self->m_data.size = 0;
	if (capacity)
		self->m_data.data = static_cast<unsigned char *>(BdAllocate(capacity));
	self->m_writePosition = 0;
	self->m_maxWritePosition = 0;
	self->m_readPosition = 0;
	self->m_failedRead = false;
	self->m_typeChecked = checked;
}
}

extern "C" unsigned BdHighBitNumber(unsigned value)
{
	unsigned index = 0;
	while (value >>= 1)
		++index;
	return index;
}

extern "C" void BdBitArrayReserve(ByteArray *bytes, unsigned required)
{
	if (bytes->capacity >= required)
		return;
	unsigned capacity = required - bytes->capacity <= bytes->capacity ? 2 * bytes->capacity : required;
	unsigned char *data = nullptr;
	if (capacity)
	{
		data = static_cast<unsigned char *>(BdAllocate(capacity));
		if (bytes->size)
			memcpy(data, bytes->data, bytes->size);
	}
	BdFree(bytes->data);
	bytes->data = data;
	bytes->capacity = capacity;
}

extern "C" bool BdBitBufferReadBits(BitBuffer *self, void *out, unsigned bits)
{
	auto *dest = static_cast<unsigned char *>(out);
	if (bits + self->m_readPosition <= self->m_maxWritePosition)
	{
		while (bits)
		{
			unsigned index = self->m_readPosition >> 3;
			unsigned shift = self->m_readPosition & 7;
			if (index >= self->m_data.size)
				break;
			unsigned count = bits < 8 ? bits : 8;
			unsigned value = self->m_data.data[index] >> shift;
			if (count + shift > 8)
			{
				if (++index >= self->m_data.size)
					break;
				value |= self->m_data.data[index] << (8 - shift);
			}
			*dest++ = value & ((1u << count) - 1);
			self->m_readPosition += count;
			bits -= count;
		}
	}
	if (!bits)
		return true;
	self->m_failedRead = true;
	return false;
}

extern "C" void BdBitBufferWriteBits(BitBuffer *self, const void *input, unsigned bits)
{
	const auto *src = static_cast<const unsigned char *>(input);
	const unsigned last = (self->m_writePosition + bits - 1) >> 3;
	if (last >= self->m_data.size)
	{
		BdBitArrayReserve(&self->m_data, last + 1);
		self->m_data.size = last + 1;
		self->m_data.data[last] = 0;
	}

	for (unsigned pos = 0; pos < bits;)
	{
		unsigned shift = self->m_writePosition & 7;
		unsigned count = bits - pos < 8 - shift ? bits - pos : 8 - shift;
		unsigned index = pos >> 3;
		unsigned value = src[index] >> (pos & 7);
		if (index < (bits - 1) >> 3)
			value |= src[index + 1] << (8 - (pos & 7));
		unsigned mask = ((1u << count) - 1) << shift;
		auto &byte = self->m_data.data[self->m_writePosition >> 3];
		byte = (byte & ~mask) | ((value << shift) & mask);
		self->m_writePosition += count;
		if (self->m_writePosition > self->m_maxWritePosition)
			self->m_maxWritePosition = self->m_writePosition;
		pos += count;
	}
}

extern "C" BitBuffer *BdConstructBitBuffer(BitBuffer *self, unsigned bits, bool checked)
{
	Init(self, BytesForBits(bits), checked);
	unsigned char marker = checked ? 0xff : 0;
	BdBitBufferWriteBits(self, &marker, 1);
	self->m_readPosition = 1;
	return self;
}

extern "C" BitBuffer *BdConstructBitBufferFromData(BitBuffer *self, const unsigned char *data,
                                                   unsigned bits, bool hasMarker)
{
	Init(self, 0, false);
	if (hasMarker && bits)
	{
		unsigned size = BytesForBits(bits);
		BdBitArrayReserve(&self->m_data, size);
		memcpy(self->m_data.data, data, size);
		self->m_data.size = size;
		self->m_writePosition = bits;
		self->m_maxWritePosition = bits;
		BdBitBufferReadBits(self, &self->m_typeChecked, 1);
	}
	else
	{
		unsigned char marker = 0;
		BdBitBufferWriteBits(self, &marker, 1);
		BdBitBufferWriteBits(self, data, bits);
		self->m_readPosition = 1;
	}
	return self;
}

extern "C" BitBuffer *BdDeleteBitBuffer(BitBuffer *self, unsigned flags)
{
	self->reference.vtable = BdBitBufferVtable;
	BdFree(self->m_data.data);
	self->m_data = {};
	BdDestroyReferencable(&self->reference);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" bool BdBitBufferGetTypeCheck(const BitBuffer *self)
{
	return self->m_typeChecked;
}

extern "C" void BdBitBufferSetTypeCheck(BitBuffer *self, bool checked)
{
	self->m_typeChecked = checked;
}

extern "C" void BdBitBufferWriteDataType(BitBuffer *self, unsigned type)
{
	if (self->m_typeChecked)
	{
		unsigned label = type < 31 ? type : 31;
		BdBitBufferWriteBits(self, &label, BdHighBitNumber(31) + 1);
	}
}
#endif
