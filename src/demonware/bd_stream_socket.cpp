// bdStreamSocket keeps a signed platform handle, including after a failed create.
#ifdef T6_STORE
#include "demonware/bd_net_start.h"
#include "demonware/bd_remote_task.h"

#include "demonware/bd_stream_socket.h"

extern "C" bool BdPlatformStreamClose(int);
extern "C" int BdPlatformStreamCreate(bool);
extern "C" bool BdPlatformStreamIsConnected(int);
extern "C" bool BdPlatformStreamIsWritable(int, int *);
extern "C" int BdPlatformStreamReceive(int, void *, unsigned);
extern "C" int BdPlatformStreamSend(int, const void *, unsigned);
extern "C" int BdConnectStream(int, const unsigned *, unsigned short);
extern "C" void BdDestroyLobbyAddress(void *);
extern "C" BdSocketAddress *BdInetAddrGetInAddr(const BdSocketAddress *, BdSocketAddress *);
extern "C" unsigned short BdAddrGetPort(const BdNetAddress *);

extern "C" BdStreamSocket *BdStreamSocketConstruct(BdStreamSocket *self)
{
	self->handle = -1;
	return self;
}

extern "C" void BdStreamSocketClose(BdStreamSocket *self)
{
	const bool closed = BdPlatformStreamClose(self->handle);
	self->handle = -1;
	if (!closed)
		BdPlatformLog(2, "err/", "bdSocket",
			R"(d:\workspace\outrun\t6\pc\dev\code\DemonWareGDK\bdCore\bdSocket\bdStreamSocket.cpp)",
			"bdStreamSocket::close", 91, "Failed to close stream socket, system resources may be leaked.");
}

extern "C" int BdStreamSocketConnect(BdStreamSocket *self, BdNetAddress *address)
{
	const unsigned short port = BdAddrGetPort(address);
	BdSocketAddress storage;
	const BdSocketAddress copy = *BdInetAddrGetInAddr(&address->socketAddress, &storage);
	const int result = BdConnectStream(self->handle, reinterpret_cast<const unsigned *>(&copy), port);
	BdDestroyLobbyAddress(address);
	return result;
}

extern "C" bool BdStreamSocketCreate(BdStreamSocket *self, bool blocking)
{
	self->handle = BdPlatformStreamCreate(blocking);
	return self->handle != -1;
}

extern "C" bool BdStreamSocketIsConnected(const BdStreamSocket *self)
{
	return BdPlatformStreamIsConnected(self->handle);
}

extern "C" bool BdStreamSocketIsWritable(const BdStreamSocket *self, int *error)
{
	*error = 1;
	return BdPlatformStreamIsWritable(self->handle, error);
}

extern "C" int BdStreamSocketReceive(const BdStreamSocket *self, void *data, unsigned size)
{
	return BdPlatformStreamReceive(self->handle, data, size);
}

extern "C" int BdStreamSocketSend(const BdStreamSocket *self, const void *data, unsigned size)
{
	return BdPlatformStreamSend(self->handle, data, size);
}
#endif
