// bdLobby/bdLobbyService.cpp and bdLobbyEventHandler.cpp
#ifdef T6_STORE
#include "demonware/bd_lobby_service_store.h"
#include "demonware/bd_channels.h"
#include <string.h>

extern "C" void *BdLobbyServiceVtable[];
extern "C" void *BdConstructLobbyConnectionListener(void *);
extern "C" void BdDestroyLobbyConnectionListener(void *);
extern "C" BdThreads::HostLookup *BdConstructHostLookup(BdThreads::HostLookup *, unsigned);
extern "C" void BdDestroyHostLookup(BdThreads::HostLookup *);
extern "C" BdNetAddress *BdInitAddress(BdNetAddress *);
extern "C" BdNetAddress *BdCopyAddr(BdNetAddress *, const BdNetAddress *);
extern "C" void BdDestroyLobbyAddress(void *);
extern "C" bool BdLobbyServiceConnect(LobbyService *, void *, const unsigned char *, unsigned, unsigned, unsigned char);
extern "C" void BdLobbyDisconnectConnection(BdReferencable *);
extern "C" void BdLobbyResetService(LobbyService *);
extern "C" void BdFree(void *);
extern "C" void BdDestroyTaskResult(TaskResult *);

extern "C" LobbyService *BdConstructLobbyService(LobbyService *self)
{
	BdConstructLobbyConnectionListener(self);
	self->vtable = BdLobbyServiceVtable;
	memset(&self->m_taskManager, 0, __builtin_offsetof(LobbyService, lookup) - sizeof(self->vtable));
	BdConstructHostLookup(&self->lookup, 0);
	BdInitAddress(&self->address);
	self->addressReady = false;
	self->status = 0;
	self->eventHandler = nullptr;
	self->connection = nullptr;
	self->connectionReady = 0;
	memset(self->auth, 0, sizeof(self->auth));
	self->unknown4b8 = 0;
	return self;
}

extern "C" LobbyService *BdDeleteLobbyService(LobbyService *self, unsigned flags)
{
	self->vtable = BdLobbyServiceVtable;
	BdLobbyResetService(self);
	if (self->connection && self->connection->release())
		self->connection = nullptr;
	BdDestroyLobbyAddress(&self->address);
	BdDestroyHostLookup(&self->lookup);
	BdDestroyLobbyConnectionListener(self);
	if ((flags & 1) && !(flags & 4))
		BdFree(self);
	return self;
}

extern "C" bool BdLobbyConnectAddress(LobbyService *self, BdNetAddress *address, const unsigned char *auth,
                                      unsigned char flags)
{
	self->addressReady = true;
	BdNetAddress copy;
	const bool connected = BdLobbyServiceConnect(self, BdCopyAddr(&copy, address), auth, 65535, 65535, flags);
	BdDestroyLobbyAddress(address);
	return connected;
}

extern "C" void BdLobbyDisconnect(LobbyService *self)
{
	if (self->connection)
		BdLobbyDisconnectConnection(self->connection);
	self->status = 0;
	BdLobbyResetService(self);
}

extern "C" void BdLobbyOnDisconnect(LobbyService *, BdReferencable **connection)
{
	BdPlatformLog(0, "info/", "lobby service",
	              R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdLobby\bdLobbyService.cpp)",
	              "bdLobbyService::onDisconnect", 1117, "Disconnected from MatchMaking Service.");
	if (*connection && (*connection)->release())
		*connection = nullptr;
}

extern "C" void BdLobbyChannelUpdate(void ***handler, const bdChannelInfo *channel, const bdChannelMember *member,
                                     unsigned char event)
{
	char name[64];
	memcpy(name, member->m_userName, sizeof(name));
	using Callback = void (*)(void *, unsigned long long, unsigned long long, char *, unsigned char);
	reinterpret_cast<Callback>((*handler)[5])(handler, channel->m_channelID, member->m_userID, name, event);
}

extern "C" void BdLobbyNotifyLeave(void *, unsigned long long, TaskResult *session)
{
	BdDestroyTaskResult(session);
}
extern "C" void BdLobbySetEventHandler(LobbyService *self, void *handler)
{
	self->eventHandler = handler;
}
#endif
