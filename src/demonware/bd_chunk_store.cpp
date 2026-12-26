// bdConnection/bdPacket. The Store builds share the four-byte control
// header across cookie acknowledgements, heartbeats and shutdown messages.
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"

extern "C" void BdFree(void *);
extern "C" bool BdBytePackerRemoveBuffer(const unsigned char *, unsigned, unsigned, unsigned *, void *, unsigned);

struct bdChunk
{
	BdReferencable reference;
	unsigned m_type;
};

struct bdControlChunk
{
	bdChunk base;
	unsigned m_flags;
};

static_assert(__builtin_offsetof(bdChunk, m_type) == 0x10);
static_assert(__builtin_offsetof(bdControlChunk, m_flags) == 0x18);
static_assert(sizeof(bdControlChunk) == 0x20);

extern "C" void *BdChunkVtable[];

extern "C" bdChunk *BdConstructChunk(bdChunk *chunk, unsigned type)
{
	chunk->reference.count = 0;
	chunk->reference.vtable = BdChunkVtable;
	chunk->m_type = type;
	return chunk;
}

extern "C" void BdDestroyChunk(bdChunk *chunk)
{
	chunk->reference.vtable = BdChunkVtable;
	BdDestroyReferencable(&chunk->reference);
}

extern "C" bdChunk *BdDeleteChunk(bdChunk *chunk, unsigned flags)
{
	BdDestroyChunk(chunk);
	if ((flags & 1) && !(flags & 4))
		BdFree(chunk);
	return chunk;
}

#define CONTROL_CHUNK(Type, Code)                                            \
	extern "C" void *Bd##Type##Vtable[];                                     \
	extern "C" bdControlChunk *BdConstruct##Type(bdControlChunk *chunk)       \
	{                                                                        \
		BdConstructChunk(&chunk->base, Code);                                \
		chunk->m_flags = 0;                                                  \
		chunk->base.reference.vtable = Bd##Type##Vtable;                     \
		return chunk;                                                        \
	}                                                                        \
	extern "C" bdControlChunk *BdDelete##Type(bdControlChunk *chunk, unsigned flags) \
	{                                                                        \
		chunk->base.reference.vtable = Bd##Type##Vtable;                     \
		BdDestroyChunk(&chunk->base);                                        \
		if ((flags & 1) && !(flags & 4))                                     \
			BdFree(chunk);                                                   \
		return chunk;                                                        \
	}

CONTROL_CHUNK(CookieAckChunk, 14)
CONTROL_CHUNK(HeartbeatChunk, 6)
CONTROL_CHUNK(HeartbeatAckChunk, 7)
CONTROL_CHUNK(ShutdownChunk, 9)
CONTROL_CHUNK(ShutdownAckChunk, 10)
CONTROL_CHUNK(ShutdownCompleteChunk, 11)
#undef CONTROL_CHUNK

extern "C" unsigned BdChunkGetType(const unsigned char *data, unsigned size)
{
	unsigned offset = 0;
	unsigned char type;
	return BdBytePackerRemoveBuffer(data, size, 0, &offset, &type, 1) ? type : 0;
}

extern "C" bool BdChunkIsControl(const bdChunk *chunk)
{
	return chunk->m_type != 2;
}

extern "C" unsigned BdChunkGetSerializedSize(const bdChunk *chunk)
{
	using Serialize = unsigned (*)(const bdChunk *, unsigned char *, unsigned);
	return reinterpret_cast<Serialize>(chunk->reference.vtable[2])(chunk, nullptr, 0);
}

extern "C" unsigned BdChunkSerialize(const bdChunk *chunk, unsigned char *data, unsigned size)
{
	unsigned offset = 0;
	unsigned char type = chunk->m_type;
	BdBytePackerAppendBuffer(data, size, 0, &offset, &type, 1);
	return offset;
}

extern "C" bool BdChunkDeserialize(bdChunk *chunk, const unsigned char *data, unsigned size, unsigned *offset)
{
	unsigned char type;
	if (size - *offset < 4 || !BdBytePackerRemoveBuffer(data, size, *offset, offset, &type, 1))
		return false;
	chunk->m_type = type;
	return true;
}

extern "C" unsigned BdControlChunkSerialize(const bdControlChunk *chunk, unsigned char *data, unsigned size)
{
	unsigned offset = BdChunkSerialize(&chunk->base, data, size);
	unsigned char flags = chunk->m_flags;
	unsigned short reserved = 0;
	if (BdBytePackerAppendBuffer(data, size, offset, &offset, &flags, 1))
		BdBytePackerAppendBuffer(data, size, offset, &offset, &reserved, 2);
	return offset;
}

extern "C" bool BdControlChunkDeserialize(bdControlChunk *chunk, const unsigned char *data, unsigned size, unsigned *offset)
{
	unsigned next = *offset;
	unsigned char flags;
	unsigned short reserved;
	if (BdChunkDeserialize(&chunk->base, data, size, &next) &&
		BdBytePackerRemoveBuffer(data, size, next, &next, &flags, 1))
	{
		chunk->m_flags = flags;
		if (!BdBytePackerRemoveBuffer(data, size, next, &next, &reserved, 2))
			return false;
		*offset = next;
		return true;
	}
	chunk->m_flags = 0;
	return false;
}

struct bdDataChunk
{
	bdChunk base;
	BdReferencable *m_message;
	unsigned char m_flags;
	unsigned short m_seqNum;
};

struct bdGapNode
{
	unsigned start, end;
	bdGapNode *next, *previous;
};

struct bdGapList
{
	bdGapNode *head, *tail;
	unsigned size;
};

struct bdSAckChunk
{
	bdChunk base;
	unsigned m_flags;
	unsigned short m_cumulativeAck;
	bdGapList m_gaps;
	long long m_windowCredit;
};

static_assert(sizeof(bdDataChunk) == 0x28);
static_assert(sizeof(bdGapNode) == 0x18);
static_assert(__builtin_offsetof(bdSAckChunk, m_windowCredit) == 0x38);
extern "C" void *BdDataChunkVtable[];
extern "C" void *BdSAckChunkVtable[];
extern "C" void *BdAllocate(__SIZE_TYPE__);

extern "C" bdDataChunk *BdConstructDataChunk(bdDataChunk *chunk)
{
	BdConstructChunk(&chunk->base, 2);
	chunk->base.reference.vtable = BdDataChunkVtable;
	chunk->m_message = nullptr;
	chunk->m_flags = 0;
	chunk->m_seqNum = 0;
	return chunk;
}

extern "C" bdDataChunk *BdDeleteDataChunk(bdDataChunk *chunk, unsigned flags)
{
	chunk->base.reference.vtable = BdDataChunkVtable;
	ReleaseOwned(chunk->m_message);
	BdDestroyChunk(&chunk->base);
	if ((flags & 1) && !(flags & 4))
		BdFree(chunk);
	return chunk;
}

extern "C" unsigned char BdDataChunkGetFlags(const bdDataChunk *chunk)
{
	return chunk->m_flags;
}

extern "C" BdReferencable **BdDataChunkGetMessage(const bdDataChunk *chunk, BdReferencable **out)
{
	*out = chunk->m_message;
	if (*out)
		++(*out)->count;
	return out;
}

extern "C" unsigned short BdDataChunkGetSequenceNumber(const bdDataChunk *chunk)
{
	return chunk->m_seqNum;
}

extern "C" void BdDataChunkSetSequenceNumber(bdDataChunk *chunk, unsigned short value)
{
	chunk->m_seqNum = value;
}

extern "C" bdSAckChunk *BdConstructSAckChunk(bdSAckChunk *chunk)
{
	BdConstructChunk(&chunk->base, 5);
	chunk->base.reference.vtable = BdSAckChunkVtable;
	chunk->m_flags = 0;
	chunk->m_cumulativeAck = 0;
	chunk->m_gaps.head = chunk->m_gaps.tail = nullptr;
	chunk->m_gaps.size = 0;
	chunk->m_windowCredit = 0;
	return chunk;
}

extern "C" bdSAckChunk *BdDeleteSAckChunk(bdSAckChunk *chunk, unsigned flags)
{
	chunk->base.reference.vtable = BdSAckChunkVtable;
	auto &gaps = chunk->m_gaps;
	while (gaps.head)
	{
		auto *next = gaps.head->next;
		BdFree(gaps.head);
		gaps.head = next;
	}
	gaps.tail = nullptr;
	gaps.size = 0;
	BdDestroyChunk(&chunk->base);
	if ((flags & 1) && !(flags & 4))
		BdFree(chunk);
	return chunk;
}

extern "C" void BdSAckAppendGap(bdGapList *list, const unsigned *gap)
{
	auto *tail = list->tail;
	// B1409: a failed allocation still reaches the link updates below.
	auto *node = static_cast<bdGapNode *>(BdAllocate(sizeof(bdGapNode)));
	if (node)
	{
		node->start = gap[0];
		node->end = gap[1];
	}
	if (tail)
	{
		node->next = tail->next;
		node->previous = tail;
		if (tail->next)
			tail->next->previous = node;
		else
			list->tail = node;
		tail->next = node;
	}
	else
	{
		node->next = nullptr;
		node->previous = list->tail;
		if (list->tail)
			list->tail->next = node;
		else
			list->head = node;
		list->tail = node;
	}
	++list->size;
}

extern "C" void BdSAckChunkAddGap(bdSAckChunk *chunk, const unsigned *gap)
{
	BdSAckAppendGap(&chunk->m_gaps, gap);
}

extern "C" long long BdSAckGetWindowCredit(const bdSAckChunk *chunk)
{
	return chunk->m_windowCredit;
}

extern "C" void BdSAckSetWindowCredit(bdSAckChunk *chunk, long long credit)
{
	chunk->m_windowCredit = credit;
}

extern "C" void BdSAckSetCumulativeAck(bdSAckChunk *chunk, unsigned short ack)
{
	chunk->m_cumulativeAck = ack;
}
#endif
