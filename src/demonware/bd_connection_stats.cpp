// bdConnectionStatistics and the reference queues shared by packets and
// the unreliable send/receive windows. Store x64 layouts from the code.
#ifdef T6_STORE
#include "demonware/bd_byte_buffer_store.h"
#include "demonware/bd_bit_buffer_store.h"

extern "C" void BdFree(void *);
extern "C" void *BdPacketVtable[];
extern "C" void *BdMessageVtable[];
extern "C" void *BdUnreliableSendWindowVtable[];
extern "C" void *BdUnreliableReceiveWindowVtable[];

namespace
{
struct ConnectionStatistics
{
	unsigned m_bytesSent;
	unsigned m_bytesSentPerSecond;
	unsigned m_avgBytesSent;
	unsigned m_lastBytesSent;
	unsigned m_bytesRecv;
	unsigned m_avgPacketSentSize;
	unsigned m_avgPacketRecvSize;
	unsigned m_maxPacketSizeSent;
	unsigned m_minPacketSizeSent;
	unsigned m_maxPacketSizeRecv;
	unsigned m_minPacketSizeRecv;
	unsigned m_packetsSent;
	unsigned m_packetsRecv;
	float m_maxRTT;
	float m_minRTT;
	float m_avgRTT;
};

void RecordSize(unsigned size, unsigned &maximum, unsigned &minimum, unsigned &average)
{
	if (size > maximum)
		maximum = size;
	if (size < minimum)
		minimum = size;
	average = average ? (average + size) >> 1 : size;
}

struct Message
{
	BdReferencable reference;
	unsigned char m_type;
	BdReferencable *m_payload;
	bool m_payloadTypeChecked;
	BdReferencable *m_unencPayload;
};

struct Node
{
	BdReferencable *value;
	Node *next, *previous;
};

struct ReferenceList
{
	Node *head, *tail;
	unsigned size;
};

struct Packet
{
	void **vtable;
	ReferenceList m_chunks;
	BdReferencable *m_me;
	unsigned m_tag;
	unsigned m_bufferSize;
	unsigned m_currentSize;
};

struct SendWindow
{
	void **vtable;
	unsigned short m_seqNumber;
	ReferenceList m_sendQueue;
};

struct ReceiveWindow
{
	void **vtable;
	int m_seqNumber;
	ReferenceList m_recvQueue;
};

static_assert(sizeof(ConnectionStatistics) == 0x40);
static_assert(__builtin_offsetof(ConnectionStatistics, m_maxRTT) == 0x34);
static_assert(__builtin_offsetof(Message, m_unencPayload) == 0x28);
static_assert(__builtin_offsetof(Packet, m_tag) == 0x28);
static_assert(__builtin_offsetof(SendWindow, m_sendQueue) == 0x10);
static_assert(__builtin_offsetof(ReceiveWindow, m_recvQueue) == 0x10);

void Empty(ReferenceList &list)
{
	list.head = nullptr;
	list.tail = nullptr;
	list.size = 0;
}
}

extern "C" ConnectionStatistics *BdConstructConnectionStatistics(ConnectionStatistics *self)
{
	*self = {};
	self->m_minPacketSizeSent = ~0u;
	self->m_minPacketSizeRecv = ~0u;
	return self;
}

extern "C" void BdConnectionStatisticsAddBytesSent(ConnectionStatistics *self, unsigned count)
{
	self->m_bytesSent += count;
}

extern "C" void BdConnectionStatisticsAddBytesRecv(ConnectionStatistics *self, unsigned count)
{
	self->m_bytesRecv += count;
}

extern "C" void BdConnectionStatisticsAddPacketsSent(ConnectionStatistics *self, unsigned count)
{
	self->m_packetsSent += count;
}

extern "C" void BdConnectionStatisticsAddPacketsRecv(ConnectionStatistics *self, unsigned count)
{
	self->m_packetsRecv += count;
}

extern "C" void BdConnectionStatisticsAddPacketSizeSent(ConnectionStatistics *self, unsigned size)
{
	RecordSize(size, self->m_maxPacketSizeSent, self->m_minPacketSizeSent, self->m_avgPacketSentSize);
}

extern "C" void BdConnectionStatisticsAddPacketSizeRecv(ConnectionStatistics *self, unsigned size)
{
	RecordSize(size, self->m_maxPacketSizeRecv, self->m_minPacketSizeRecv, self->m_avgPacketRecvSize);
}

extern "C" void BdConnectionStatisticsSetLastRTT(ConnectionStatistics *self, float rtt)
{
	if (!self->m_maxRTT && !self->m_minRTT)
		self->m_minRTT = self->m_maxRTT = rtt;
	self->m_maxRTT = self->m_maxRTT > rtt ? self->m_maxRTT : rtt;
	self->m_minRTT = self->m_minRTT < rtt ? self->m_minRTT : rtt;
	self->m_avgRTT = rtt;
}

extern "C" bool BdMessageHasPayload(const Message *self)
{
	return self->m_payload != nullptr;
}

extern "C" bool BdMessageHasUnencryptedPayload(const Message *self)
{
	return self->m_unencPayload != nullptr;
}

extern "C" BdReferencable **BdMessageGetUnencryptedPayload(const Message *self, BdReferencable **out)
{
	*out = self->m_unencPayload;
	if (*out)
		++(*out)->count;
	return out;
}

extern "C" Message *BdDeleteMessage(Message *self, unsigned flags)
{
	self->reference.vtable = BdMessageVtable;
	ReleaseOwned(self->m_unencPayload);
	ReleaseOwned(self->m_payload);
	BdDestroyReferencable(&self->reference);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" void BdClearReferenceList(ReferenceList *list)
{
	while (list->head)
	{
		Node *node = list->head;
		Node *next = node->next;
		ReleaseOwned(node->value);
		BdFree(node);
		list->head = next;
	}
	list->tail = nullptr;
	list->size = 0;
}

extern "C" Packet *BdConstructPacketWithTag(Packet *self, unsigned tag, unsigned capacity)
{
	self->vtable = BdPacketVtable;
	Empty(self->m_chunks);
	self->m_me = nullptr;
	self->m_tag = tag;
	self->m_bufferSize = capacity - 6;
	self->m_currentSize = 6;
	return self;
}

extern "C" Packet *BdConstructPacket(Packet *self)
{
	self->vtable = BdPacketVtable;
	Empty(self->m_chunks);
	self->m_me = nullptr;
	self->m_tag = 0;
	self->m_bufferSize = 0;
	self->m_currentSize = 0;
	return self;
}

extern "C" bool BdPacketIsEmpty(const Packet *self)
{
	return !self->m_chunks.size;
}

extern "C" void BdDestroyPacket(Packet *self)
{
	self->vtable = BdPacketVtable;
	ReleaseOwned(self->m_me);
	BdClearReferenceList(&self->m_chunks);
}

extern "C" Packet *BdDeletePacket(Packet *self, unsigned flags)
{
	BdDestroyPacket(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" int *BdConstructSequenceNumber(int *self, int value)
{
	*self = value;
	return self;
}

extern "C" SendWindow *BdConstructUnreliableSendWindow(SendWindow *self)
{
	self->vtable = BdUnreliableSendWindowVtable;
	self->m_seqNumber = 0;
	Empty(self->m_sendQueue);
	return self;
}

extern "C" ReceiveWindow *BdConstructUnreliableReceiveWindow(ReceiveWindow *self)
{
	self->vtable = BdUnreliableReceiveWindowVtable;
	BdConstructSequenceNumber(&self->m_seqNumber, -1);
	Empty(self->m_recvQueue);
	return self;
}

extern "C" void BdDestroyUnreliableSendWindow(SendWindow *self)
{
	self->vtable = BdUnreliableSendWindowVtable;
	BdClearReferenceList(&self->m_sendQueue);
}

extern "C" void BdDestroyUnreliableReceiveWindow(ReceiveWindow *self)
{
	self->vtable = BdUnreliableReceiveWindowVtable;
	BdClearReferenceList(&self->m_recvQueue);
}

extern "C" SendWindow *BdDeleteUnreliableSendWindow(SendWindow *self, unsigned flags)
{
	BdDestroyUnreliableSendWindow(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" ReceiveWindow *BdDeleteUnreliableReceiveWindow(ReceiveWindow *self, unsigned flags)
{
	BdDestroyUnreliableReceiveWindow(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

// The same linked-list pop is used by the pending task queue.
extern "C" void BdPendingTaskPop(ReferenceList *);

extern "C" void BdResetUnreliableSendWindow(SendWindow *self)
{
	self->m_seqNumber = 0;
	while (self->m_sendQueue.size)
		BdPendingTaskPop(&self->m_sendQueue);
}

extern "C" void BdResetUnreliableReceiveWindow(ReceiveWindow *self)
{
	self->m_seqNumber = -1;
	while (self->m_recvQueue.size)
		BdPendingTaskPop(&self->m_recvQueue);
}

extern "C" BdReferencable **BdUnreliableReceiveWindowGetNext(ReceiveWindow *self, BdReferencable **out)
{
	*out = nullptr;
	ReferenceList &queue = self->m_recvQueue;
	if (queue.size)
	{
		if (&queue.head->value != out)
		{
			*out = queue.head->value;
			if (*out)
				++(*out)->count;
		}
		BdPendingTaskPop(&queue);
	}
	return out;
}

// bdSequenceNumber uses signed comparisons and wrapping 32-bit arithmetic.
extern "C" bool BdSequenceNumberNotEqual(const int *lhs, const int *rhs)
{
	return *lhs != *rhs;
}

extern "C" bool BdSequenceNumberLess(const int *lhs, const int *rhs)
{
	return *lhs < *rhs;
}

extern "C" bool BdSequenceNumberLessEqual(const int *lhs, const int *rhs)
{
	return *lhs <= *rhs;
}

extern "C" bool BdSequenceNumberGreater(const int *lhs, const int *rhs)
{
	return *lhs > *rhs;
}

extern "C" unsigned *BdSequenceNumberPostIncrement(unsigned *self, unsigned *out)
{
	unsigned old = *self;
	*out = old;
	*self = old + 1;
	return out;
}

extern "C" unsigned *BdSequenceNumberAdd(const unsigned *lhs, unsigned *out, const unsigned *rhs)
{
	*out = *lhs + *rhs;
	return out;
}

extern "C" unsigned *BdSequenceNumberSubtract(const unsigned *lhs, unsigned *out, const unsigned *rhs)
{
	*out = *lhs - *rhs;
	return out;
}

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void *BdByteBufferVtable[];

extern "C" ByteBuffer *BdConstructByteBuffer(ByteBuffer *self, unsigned size, bool checked)
{
	self->reference.count = 0;
	self->reference.vtable = BdByteBufferVtable;
	self->size = size;
	self->data = nullptr;
	self->typeChecked = checked;
	self->typeCheckedCopy = checked;
	self->allocatedData = false;
	if (size)
	{
		self->data = static_cast<unsigned char *>(BdAllocate(size));
		self->allocatedData = true;
	}
	self->writePtr = self->data;
	self->cursor = self->data;
	return self;
}

namespace
{
void AssignBuffer(BdReferencable *&slot, BdReferencable *buffer)
{
	ReleaseOwned(slot);
	slot = buffer;
	if (slot)
		++slot->count;
}
}

extern "C" Message *BdConstructMessage(Message *self, unsigned char type, const unsigned char *data,
                                       unsigned size, bool hasMarker, const void *extra, unsigned extraSize)
{
	self->reference.count = 0;
	self->reference.vtable = BdMessageVtable;
	self->m_type = type;
	self->m_payload = nullptr;
	self->m_payloadTypeChecked = false;
	self->m_unencPayload = nullptr;

	if (data && size)
	{
		auto *bits = static_cast<BitBuffer *>(BdAllocate(sizeof(BitBuffer)));
		if (bits)
			bits = BdConstructBitBufferFromData(bits, data, size * 8, hasMarker);
		AssignBuffer(self->m_payload, reinterpret_cast<BdReferencable *>(bits));
		self->m_payloadTypeChecked = BdBitBufferGetTypeCheck(reinterpret_cast<BitBuffer *>(self->m_payload));
	}
	if (extra && extraSize)
	{
		auto *bytes = static_cast<ByteBuffer *>(BdAllocate(sizeof(ByteBuffer)));
		if (bytes)
			bytes = BdConstructByteBuffer(bytes, extraSize, false);
		AssignBuffer(self->m_unencPayload, reinterpret_cast<BdReferencable *>(bytes));
		BdByteBufferWrite(self->m_unencPayload, extra, extraSize);
	}
	return self;
}

extern "C" BdReferencable **BdMessageGetPayload(Message *self, BdReferencable **out)
{
	if (!self->m_payload)
	{
		auto *bits = static_cast<BitBuffer *>(BdAllocate(sizeof(BitBuffer)));
		if (bits)
			bits = BdConstructBitBuffer(bits, 0, self->m_payloadTypeChecked);
		AssignBuffer(self->m_payload, reinterpret_cast<BdReferencable *>(bits));
	}
	*out = self->m_payload;
	if (*out)
		++(*out)->count;
	return out;
}
#endif
