// bdCore/bdSocket/bdSocket.cpp
#ifdef T6_STORE
#include "demonware/bd_net_start.h"
#include "demonware/bd_task_results.h"
#include "demonware/bd_remote_task.h"

extern "C" bool BdPlatformCloseSocket(int *);
extern "C" int BdPlatformSocketCreate(bool, bool);
extern "C" int BdPlatformSocketBind(int *, const BdSocketAddress *, unsigned short);
extern "C" int BdPlatformSocketReceiveFrom(int, BdSocketAddress *, unsigned short *, void *, unsigned);
extern "C" BdSocketAddress *BdInitPlatformAddress(BdSocketAddress *);
extern "C" BdSocketAddress *BdInetAddrAny(BdSocketAddress *);
extern "C" BdSocketAddress *BdInetAddrGetInAddr(const BdSocketAddress *, BdSocketAddress *);
extern "C" unsigned short BdAddrGetPort(const BdNetAddress *);
extern "C" BdNetAddress *BdConstructAddrWithPort(BdNetAddress *, const BdSocketAddress *, unsigned short);
extern "C" BdSocketAddress *BdConstructInetAddrFromInAddr(BdSocketAddress *, const BdSocketAddress *);
extern "C" void BdAddrSet(BdNetAddress *, const BdSocketAddress *, unsigned short);
extern "C" void BdDestroyLobbyAddress(void *);

extern "C" bool BdSocketCreate(bdSocket *self, bool blocking, bool broadcast, bool)
{
	constexpr auto file = R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdCore\bdSocket\bdSocket.cpp)";
	if (self->m_handle != -1)
	{
		BdPlatformLog(2, "err/", "socket", file, "bdSocket::create", 55, "bdSocket::create(), already created.");
		return false;
	}
	const int handle = BdPlatformSocketCreate(blocking, broadcast);
	if (handle < 0)
	{
		BdPlatformLog(2, "err/", "socket", file, "bdSocket::create", 45, "Failed to create socket. Err: %i", handle);
		return false;
	}
	self->m_handle = handle;
	return true;
}

extern "C" int BdSocketBindAddress(bdSocket *self, const BdNetAddress *address)
{
	const auto port = BdAddrGetPort(address);
	BdSocketAddress storage;
	const BdSocketAddress copy = *BdInetAddrGetInAddr(&address->socketAddress, &storage);
	return BdPlatformSocketBind(&self->m_handle, &copy, port);
}

extern "C" int BdSocketBindPort(bdSocket *self, unsigned short port)
{
	BdSocketAddress any;
	BdNetAddress local;
	BdConstructAddrWithPort(&local, BdInetAddrAny(&any), port);
	BdDestroyLobbyAddress(&any);
	const int result = BdSocketBindAddress(self, &local);
	BdDestroyLobbyAddress(&local);
	return result;
}

extern "C" int BdSocketSendTo(bdSocket *self, const BdNetAddress *address, const char *data, unsigned size)
{
	const auto port = BdAddrGetPort(address);
	BdSocketAddress storage;
	const BdSocketAddress copy = *BdInetAddrGetInAddr(&address->socketAddress, &storage);
	return BdSendTo(self->m_handle, &copy, port, data, size);
}

extern "C" int BdSocketReceiveFrom(bdSocket *self, BdNetAddress *address, void *data, unsigned size)
{
	BdSocketAddress storage;
	BdInitPlatformAddress(&storage);
	unsigned short port = 0;
	const int result = BdPlatformSocketReceiveFrom(self->m_handle, &storage, &port, data, size);
	// The platform's truncated datagram status also supplies a sender.
	if (result >= 0 || result == -5)
	{
		BdSocketAddress sender;
		BdAddrSet(address, BdConstructInetAddrFromInAddr(&sender, &storage), port);
		BdDestroyLobbyAddress(&sender);
	}
	return result;
}

extern "C" bool BdSocketClose(bdSocket *self)
{
	return BdPlatformCloseSocket(&self->m_handle);
}
#endif
