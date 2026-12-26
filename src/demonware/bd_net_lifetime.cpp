// bdNet/bdNetImpl and bdConnection/bdConnectionStore shutdown and copies.
#ifdef T6_STORE
#include "demonware/bd_connection_store.h"
#include "demonware/bd_net_start.h"
#include "demonware/bd_remote_task.h"
#include <string.h>

extern "C" void *BdAllocate(__SIZE_TYPE__);
extern "C" void BdFree(void *);
extern "C" void *BdNetImplVtable[];
extern "C" void **BdCopyAuthString(void **, const void *);
extern "C" void BdDestroyAuthString(void **);
extern "C" BdSocketAddress *BdCopyInetAddr(BdSocketAddress *, const BdSocketAddress *);
extern "C" BdNetAddress *BdCopyAddr(BdNetAddress *, const BdNetAddress *);
extern "C" void BdDestroyLobbyAddress(void *);
extern "C" void BdDestroyUpnp(void *);
extern "C" void BdHostLookupQuit(void *);
extern "C" bool BdNatClientQuit(void *);
extern "C" void BdDestroyNatClient(void *);
extern "C" void BdIpClientQuit(void *);
extern "C" void BdDestroyIpClient(void *);

namespace
{
struct Entry
{
	BdReferencable *value;
	BdReferencable *key;
	Entry *next;
};

struct ConnectionMap
{
	unsigned size, capacity;
	float loadFactor;
	unsigned threshold;
	Entry **buckets;
	BdReferencable *held;
};

struct SocketRouter
{
	unsigned char unknown0[0x48];
	BdNetArray<BdReferencable *> addressMap;
};

struct ConnectionStore
{
	SocketRouter *socket;
	ConnectionMap connections;
	unsigned status;
	BdNetArray<void *> listeners;
	unsigned long long shutdownTimer;
	BdNetArray<BdReferencable *> *addrMap;
	BdConnectionStoreConfig config;
};

struct VirtualObject
{
	void **vtable;
	void destroy()
	{
		reinterpret_cast<void (*)(VirtualObject *, unsigned)>(vtable[0])(this, 1);
	}
};

struct NetImpl
{
	void **vtable;
	BdNetStartParams params;
	ConnectionStore connectionStore;
	VirtualObject *socketRouter;
	unsigned status;
	void *ipDiscClient;
	void *natTypeDiscClient;
	VirtualObject *getHostByName;
	alignas(8) unsigned char upnp[0x4b38];
	BdNetArray<BdNetAddress> natTravAddrs;
	unsigned currentNatTravAddrIndex, currentNatTravHostIndex, upnpCollisionRetryCount;
};
static_assert(__builtin_offsetof(ConnectionStore, listeners) == 0x30);
static_assert(__builtin_offsetof(NetImpl, connectionStore) == 0x188);
static_assert(__builtin_offsetof(NetImpl, socketRouter) == 0x1e8);
static_assert(__builtin_offsetof(NetImpl, upnp) == 0x210);
static_assert(__builtin_offsetof(NetImpl, natTravAddrs) == 0x4d48);
static_assert(sizeof(NetImpl) == 0x4d68);
}

extern "C" BdUpnpConfig *BdCopyUpnpConfig(BdUpnpConfig *self, const BdUpnpConfig *source)
{
	self->discoveryTimeout = source->discoveryTimeout;
	self->responseTimeout = source->responseTimeout;
	self->connectTimeout = source->connectTimeout;
	self->runMode = source->runMode;
	self->discoveryRetries = source->discoveryRetries;
	self->disabled = source->disabled;
	BdCopyInetAddr(&self->gatewayAddr, &source->gatewayAddr);
	self->onlyUseGateway = source->onlyUseGateway;
	return self;
}

extern "C" BdSocketAddress *BdCopyNetAddressArray(BdNetArray<BdSocketAddress> *, const BdNetArray<BdSocketAddress> *source)
{
	if (!source->capacity)
		return nullptr;
	auto *data = static_cast<BdSocketAddress *>(BdAllocate(source->capacity * sizeof(BdSocketAddress)));
	for (unsigned i = 0; i < source->size; ++i)
		if (data || i)
			BdCopyInetAddr(data + i, source->data + i);
	return data;
}

extern "C" void **BdCopyNetHostArray(BdNetArray<void *> *, const BdNetArray<void *> *source)
{
	if (!source->capacity)
		return nullptr;
	auto **data = static_cast<void **>(BdAllocate(source->capacity * sizeof(void *)));
	for (unsigned i = 0; i < source->size; ++i)
		if (data || i)
			BdCopyAuthString(data + i, source->data + i);
	return data;
}

extern "C" BdNetStartParams *BdCopyNetStartParams(BdNetStartParams *self, const BdNetStartParams *source)
{
	self->online = source->online;
	self->gamePort = source->gamePort;
	self->socket = source->socket;
	self->discoveryHosts.capacity = source->discoveryHosts.capacity;
	self->discoveryHosts.size = source->discoveryHosts.size;
	self->discoveryHosts.data = BdCopyNetHostArray(&self->discoveryHosts, &source->discoveryHosts);
	self->discoveryPort = source->discoveryPort;
	self->localAddresses.capacity = source->localAddresses.capacity;
	self->localAddresses.size = source->localAddresses.size;
	self->localAddresses.data = BdCopyNetAddressArray(&self->localAddresses, &source->localAddresses);
	BdCopyAddr(&self->publicAddress, &source->publicAddress);
	self->discoveryRetries = source->discoveryRetries;
	self->discoveryTimeout = source->discoveryTimeout;
	BdCopyUpnpConfig(&self->upnpConfig, &source->upnpConfig);
	self->bindAny = source->bindAny;
	self->localNatType = source->localNatType;
	memcpy(&self->routerConfig, &source->routerConfig, sizeof(self->routerConfig));
	return self;
}

extern "C" void BdDestroyNetHostArray(BdNetArray<void *> *array)
{
	for (unsigned i = 0; i < array->size; ++i)
		BdDestroyAuthString(&array->data[i]);
	BdFree(array->data);
	*array = {};
}

extern "C" void BdDestroyNetStartParams(BdNetStartParams *self)
{
	BdDestroyLobbyAddress(&self->upnpConfig.gatewayAddr);
	BdDestroyLobbyAddress(&self->publicAddress);
	auto &array = self->localAddresses;
	for (unsigned i = 0; i < array.size; ++i)
		BdDestroyLobbyAddress(&array.data[i]);
	BdFree(array.data);
	array = {};
	BdDestroyNetHostArray(&self->discoveryHosts);
}

extern "C" void BdClearConnectionMap(ConnectionMap *map)
{
	for (unsigned i = 0; i < map->capacity; ++i)
	{
		auto *node = map->buckets[i];
		while (node)
		{
			auto *next = node->next;
			ReleaseOwned(node->key);
			ReleaseOwned(node->value);
			BdFree(node);
			node = next;
		}
		map->buckets[i] = nullptr;
	}
	map->size = 0;
}

extern "C" void BdDestroyConnectionArray(BdNetArray<void *> *array)
{
	BdFree(array->data);
	*array = {};
}

extern "C" void BdDestroyConnectionStore(ConnectionStore *self)
{
	BdClearConnectionMap(&self->connections);
	BdDestroyConnectionArray(&self->listeners);
	BdFree(self->listeners.data);
	self->listeners = {};
	BdClearConnectionMap(&self->connections);
	BdFree(self->connections.buckets);
	ReleaseOwned(self->connections.held);
}

extern "C" VirtualObject *BdNetGetSocketRouter(const NetImpl *self)
{
	return self->socketRouter;
}

extern "C" unsigned BdNetGetStatus(const NetImpl *self)
{
	return self->status;
}

extern "C" void BdDestroyNetImpl(NetImpl *self)
{
	self->vtable = BdNetImplVtable;
	if (self->getHostByName)
	{
		BdHostLookupQuit(self->getHostByName);
		if (self->getHostByName)
			self->getHostByName->destroy();
		self->getHostByName = nullptr;
	}
	if (self->natTypeDiscClient)
	{
		BdNatClientQuit(self->natTypeDiscClient);
		if (self->natTypeDiscClient)
		{
			BdDestroyNatClient(self->natTypeDiscClient);
			BdFree(self->natTypeDiscClient);
		}
		self->natTypeDiscClient = nullptr;
	}
	if (self->ipDiscClient)
	{
		BdIpClientQuit(self->ipDiscClient);
		if (self->ipDiscClient)
		{
			BdDestroyIpClient(self->ipDiscClient);
			BdFree(self->ipDiscClient);
		}
		self->ipDiscClient = nullptr;
	}
	if (self->socketRouter)
	{
		auto *router = self->socketRouter;
		reinterpret_cast<void (*)(VirtualObject *)>(router->vtable[5])(router);
		if (self->socketRouter)
			self->socketRouter->destroy();
		self->socketRouter = nullptr;
	}
	auto &array = self->natTravAddrs;
	for (unsigned i = 0; i < array.size; ++i)
		BdDestroyLobbyAddress(&array.data[i]);
	BdFree(array.data);
	array = {};
	BdDestroyUpnp(self->upnp);
	BdDestroyConnectionStore(&self->connectionStore);
	BdDestroyNetStartParams(&self->params);
}

extern "C" NetImpl *BdDeleteNetImpl(NetImpl *self, unsigned flags)
{
	BdDestroyNetImpl(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" unsigned BdRoundUpPowerOfTwo(unsigned);

extern "C" ConnectionStore *BdConstructConnectionStore(ConnectionStore *self)
{
	self->socket = nullptr;
	auto &map = self->connections;
	map.held = nullptr;
	map.size = 0;
	map.capacity = BdRoundUpPowerOfTwo(4);
	map.loadFactor = 0.75f;
	map.threshold = static_cast<unsigned>(map.capacity * map.loadFactor);
	map.buckets = static_cast<Entry **>(BdAllocate(map.capacity * sizeof(Entry *)));
	memset(map.buckets, 0, map.capacity * sizeof(Entry *));
	self->status = 0;
	self->listeners = {};
	self->shutdownTimer = 0;
	self->addrMap = nullptr;
	BdConstructConnectionStoreConfig(&self->config);
	return self;
}

extern "C" void BdDestroyConnectionMap(ConnectionMap *map)
{
	BdClearConnectionMap(map);
	BdFree(map->buckets);
	ReleaseOwned(map->held);
}

extern "C" void BdDestroyDispatchArray(BdNetArray<void *> *array)
{
	BdFree(array->data);
	*array = {};
}

extern "C" bool BdConnectionStoreInit(ConnectionStore *self, SocketRouter *router, const BdConnectionStoreConfig *config)
{
	constexpr auto source = R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdConnection\bdConnectionStore.cpp)";
	if (self->status)
	{
		BdPlatformLog(1, "warn/", "bdConnection/connectionstore", source,
		              "bdConnectionStore::init", 45, "init() called multiple times.");
		return false;
	}
	if (!router)
	{
		BdPlatformLog(2, "err/", "bdConnection/connectionstore", source,
		              "bdConnectionStore::init", 50, "A valid socket router pointer is required by this class");
		return false;
	}
	self->socket = router;
	self->addrMap = &router->addressMap;
	self->config = *config;
	self->status = 1;
	return true;
}

namespace
{
struct DispatchMessage
{
	BdReferencable *message;
	BdReferencable *connection;
};

struct Interceptor
{
	void **vtable;
};
}

extern "C" DispatchMessage *BdConstructDispatchMessage(DispatchMessage *self, BdReferencable **message,
                                                        BdReferencable **connection)
{
	self->message = *message;
	if (self->message)
		++self->message->count;
	self->connection = *connection;
	if (self->connection)
		++self->connection->count;
	ReleaseOwned(*message);
	ReleaseOwned(*connection);
	return self;
}

extern "C" void BdDestroyDispatchMessage(DispatchMessage *self)
{
	ReleaseOwned(self->connection);
	ReleaseOwned(self->message);
}

extern "C" void BdDispatcherProcess(BdNetArray<Interceptor *> *handlers, BdReferencable **connection)
{
	using Read = bool (*)(BdReferencable *, BdReferencable **);
	using Process = bool (*)(Interceptor *, DispatchMessage *);
	BdReferencable *message = nullptr;
	while (reinterpret_cast<Read>((*connection)->vtable[3])(*connection, &message))
	{
		auto *owner = *connection;
		if (owner)
			++owner->count;
		auto *payload = message;
		if (payload)
			++payload->count;
		DispatchMessage current;
		BdConstructDispatchMessage(&current, &payload, &owner);
		for (unsigned i = 0; i < handlers->size; ++i)
		{
			auto *handler = handlers->data[i];
			if (reinterpret_cast<Process>(handler->vtable[1])(handler, &current))
				break;
		}
		BdDestroyDispatchMessage(&current);
	}
	ReleaseOwned(message);
	ReleaseOwned(*connection);
}
#endif
