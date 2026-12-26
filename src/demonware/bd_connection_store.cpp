// bdConnection/bdConnection.cpp and bdConnectionStoreConfig.cpp
#ifdef T6_STORE
#include "demonware/bd_connection_store.h"
#include "demonware/bd_lobby_service_store.h"

extern "C" void *BdConnectionVtable[];
extern "C" void BdDestroyReferencable(BdReferencable *);
extern "C" void BdFree(void *);

namespace
{
struct Connection;
struct Listener
{
	struct Methods
	{
		void *destroy;
		void (*connected)(Listener *, Connection **);
		void (*failed)(Listener *, Connection **);
		void (*disconnected)(Listener *, Connection **);
	};
	Methods *vtable;
};

struct Connection
{
	BdReferencable reference;
	BdReferencable *m_addr;
	BdReferencable *m_addrHandle;
	Listener **m_listeners;
	unsigned capacity;
	unsigned size;
	unsigned m_maxTransmissionRate;
	enum Status : unsigned { Initial, Connecting, Connected, Disconnecting, Closed } m_status;
};

static_assert(sizeof(Connection) == 0x38);
static_assert(__builtin_offsetof(Connection, m_status) == 0x34);
}

extern "C" Connection *BdConstructConnection(Connection *self)
{
	self->reference.count = 0;
	self->reference.vtable = BdConnectionVtable;
	self->m_addr = nullptr;
	self->m_addrHandle = nullptr;
	self->m_listeners = nullptr;
	self->capacity = self->size = 0;
	self->m_maxTransmissionRate = 0;
	self->m_status = Connection::Initial;
	return self;
}

extern "C" void BdDestroyConnection(Connection *self)
{
	self->reference.vtable = BdConnectionVtable;
	BdFree(self->m_listeners);
	self->m_listeners = nullptr;
	self->capacity = self->size = 0;
	ReleaseOwned(self->m_addrHandle);
	ReleaseOwned(self->m_addr);
	BdDestroyReferencable(&self->reference);
}

extern "C" Connection *BdDeleteConnection(Connection *self, unsigned flags)
{
	BdDestroyConnection(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" void BdConnectionClose(Connection *self)
{
	self->m_status = Connection::Closed;
}

extern "C" bool BdConnectionConnect(Connection *self)
{
	self->m_status = Connection::Connecting;
	return true;
}

extern "C" void BdConnectionDisconnect(Connection *self)
{
	self->m_status = Connection::Disconnecting;
}

extern "C" unsigned BdConnectionGetStatus(const Connection *self)
{
	return self->m_status;
}

extern "C" void BdConnectionSetAddressHandle(Connection *self, BdReferencable *const *handle)
{
	if (handle == &self->m_addrHandle)
		return;
	if (self->m_addrHandle)
		self->m_addrHandle->release();
	self->m_addrHandle = *handle;
	if (*handle)
		++(*handle)->count;
}

extern "C" void BdConnectionNotifyListeners(Connection *self)
{
	const bool connecting = self->m_status == Connection::Connecting;
	if (!connecting && self->m_status != Connection::Disconnecting)
		return;
	for (unsigned i = 0; i < self->size; ++i)
	{
		Listener *listener = self->m_listeners[i];
		Connection *ref = self;
		++self->reference.count;
		auto notify = connecting ? listener->vtable->connected : listener->vtable->disconnected;
		notify(listener, &ref);
	}
	self->m_status = connecting ? Connection::Connected : Connection::Closed;
}

extern "C" void BdResetConnectionStoreConfig(BdConnectionStoreConfig *config)
{
	config->m_maxReceiveIterations = 100;
	config->m_maxShutdownDuration = 5.0f;
	config->m_maxFlushIterations = 5;
}

extern "C" BdConnectionStoreConfig *BdConstructConnectionStoreConfig(BdConnectionStoreConfig *config)
{
	BdResetConnectionStoreConfig(config);
	return config;
}

extern "C" void BdStopwatchStart(unsigned long long *);
extern "C" int *BdConstructSequenceNumber(int *, int);
extern "C" bool BdSequenceNumberLess(const int *, const int *);

namespace
{
struct MessageFrame
{
	BdReferencable *chunk;
	unsigned long long timer;
	unsigned short sendCount;
	bool flagged;
};

struct ReliableSendWindow
{
	int lastAcked, nextFree;
	float timeoutPeriod;
	unsigned char retransmitThreshold;
	MessageFrame frame[128];
	long long remoteReceiveWindowCredit, flightSize, partialBytesAcked, slowStartThreshold, congestionWindow;
	unsigned long long lastSent;
};

struct ReliableReceiveWindow
{
	int newest, lastCumulative, lastDispatched;
	BdReferencable *frame[128];
	bool shouldAck;
	long long recvWindowCredit, recvWindowUsedCredit;
	BdReferencable *sack;
};

struct ControlNode
{
	BdReferencable *chunk;
	unsigned char data[8];
	ControlNode *next, *previous;
};

struct ControlQueue
{
	ControlNode *head, *tail;
	unsigned size;
};

struct Unicast
{
	Connection connection;
	unsigned char stats[0x40];
	ReliableSendWindow *reliableSendWindow;
	ReliableReceiveWindow *reliableReceiveWindow;
	unsigned char windows[0x100 - 0x88];
	int state;
	unsigned char timers[0x140 - 0x104];
	unsigned long long shutdownGuard;
};

static_assert(sizeof(ReliableSendWindow) == 0xc40);
static_assert(sizeof(ReliableReceiveWindow) == 0x430);
static_assert(__builtin_offsetof(Unicast, reliableSendWindow) == 0x78);
static_assert(__builtin_offsetof(Unicast, state) == 0x100);
static_assert(__builtin_offsetof(Unicast, shutdownGuard) == 0x140);
constexpr auto unicastSource =
	R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdConnection\bdUnicastConnection.cpp)";
}

extern "C" bool BdUnicastSendInit(Unicast *);

extern "C" MessageFrame *BdConstructMessageFrame(MessageFrame *frame)
{
	frame->chunk = nullptr;
	frame->timer = 0;
	frame->sendCount = 0;
	frame->flagged = false;
	return frame;
}

extern "C" ReliableSendWindow *BdConstructReliableSendWindow(ReliableSendWindow *self)
{
	BdConstructSequenceNumber(&self->lastAcked, -1);
	BdConstructSequenceNumber(&self->nextFree, 0);
	for (auto &frame : self->frame)
		BdConstructMessageFrame(&frame);
	self->remoteReceiveWindowCredit = 15000;
	self->flightSize = 0;
	self->partialBytesAcked = 0;
	self->slowStartThreshold = 15000;
	self->congestionWindow = 2576;
	self->lastSent = 0;
	self->timeoutPeriod = 0.3f;
	self->retransmitThreshold = 3;
	BdStopwatchStart(&self->lastSent);
	return self;
}

extern "C" void BdDestroyReliableSendWindow(ReliableSendWindow *self)
{
	for (int i = 127; i >= 0; --i)
		ReleaseOwned(self->frame[i].chunk);
}

extern "C" bool BdReliableSendWindowIsEmpty(const ReliableSendWindow *self)
{
	for (int i = self->lastAcked; BdSequenceNumberLess(&i, &self->nextFree); ++i)
		if (self->frame[i & 127].chunk)
			return false;
	return true;
}

extern "C" void BdReliableSendWindowSetTimeout(ReliableSendWindow *self, float timeout)
{
	self->timeoutPeriod = timeout;
}

extern "C" ReliableReceiveWindow *BdConstructReliableReceiveWindow(ReliableReceiveWindow *self)
{
	BdConstructSequenceNumber(&self->newest, -1);
	BdConstructSequenceNumber(&self->lastCumulative, -1);
	BdConstructSequenceNumber(&self->lastDispatched, -1);
	for (auto &frame : self->frame)
		frame = nullptr;
	self->shouldAck = false;
	self->recvWindowCredit = 15000;
	self->recvWindowUsedCredit = 0;
	self->sack = nullptr;
	return self;
}

extern "C" void BdDestroyReliableReceiveWindow(ReliableReceiveWindow *self)
{
	ReleaseOwned(self->sack);
	for (int i = 127; i >= 0; --i)
		ReleaseOwned(self->frame[i]);
}

extern "C" bool BdUnicastWindowsEmpty(const Unicast *self)
{
	return !self->reliableSendWindow || BdReliableSendWindowIsEmpty(self->reliableSendWindow);
}

extern "C" void BdUnicastPopControlChunk(ControlQueue *queue)
{
	auto *node = queue->head;
	if (!node)
		return;
	queue->head = node->next;
	if (queue->tail == node)
		queue->tail = node->previous;
	else
		node->next->previous = node->previous;
	ReleaseOwned(node->chunk);
	BdFree(node);
	--queue->size;
}

extern "C" void BdUnicastCallListenersDisconnect(Unicast *self)
{
	auto &base = self->connection;
	for (unsigned i = 0; i < base.size; ++i)
	{
		auto *listener = base.m_listeners[i];
		auto *ref = &base;
		++base.reference.count;
		listener->vtable->disconnected(listener, &ref);
	}
}

extern "C" void BdUnicastClose(Unicast *self)
{
	if (self->state && self->state < 3)
	{
		auto &base = self->connection;
		for (unsigned i = 0; i < base.size; ++i)
		{
			auto *listener = base.m_listeners[i];
			auto *ref = &base;
			++base.reference.count;
			listener->vtable->failed(listener, &ref);
		}
	}
	else if (self->state)
		BdUnicastCallListenersDisconnect(self);
	self->state = 0;
}

extern "C" bool BdUnicastConnect(Unicast *self)
{
	if (!self->state && BdConnectionConnect(&self->connection) && BdUnicastSendInit(self))
	{
		self->state = 1;
		return true;
	}
	BdPlatformLog(1, "warn/", "bdConnection/connections", unicastSource, "bdUnicastConnection::connect",
	              181, "failed to connect!");
	return false;
}

extern "C" void BdUnicastDisconnect(Unicast *self)
{
	if (self->state == 1 || self->state == 2)
		reinterpret_cast<void (*)(Unicast *)>(self->connection.reference.vtable[7])(self);
	else if (self->state == 3)
	{
		self->state = 4;
		BdStopwatchStart(&self->shutdownGuard);
	}
}

extern "C" unsigned BdUnicastGetStatus(const Unicast *self)
{
	switch (self->state)
	{
	case 1:
	case 2: return Connection::Connecting;
	case 3: return Connection::Connected;
	case 4:
	case 5:
	case 6:
	case 7: return Connection::Disconnecting;
	case 0: break;
	default:
		BdPlatformLog(1, "warn/", "bdConnection/connections", unicastSource, "bdUnicastConnection::getStatus",
		              290, "Unknown state");
	}
	return Connection::Closed;
}

extern "C" void BdClearControlQueue(ControlQueue *queue)
{
	while (queue->head)
	{
		auto *node = queue->head;
		auto *next = node->next;
		ReleaseOwned(node->chunk);
		BdFree(node);
		queue->head = next;
	}
	queue->tail = nullptr;
	queue->size = 0;
}
#endif
