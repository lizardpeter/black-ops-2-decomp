// bdUPnP and bdUPnPDevice lifetime, status and address accessors.
#ifdef T6_STORE
#include "demonware/bd_net_start.h"
#include "demonware/bd_stream_socket.h"
#include "demonware/bd_task_results.h"
#include <string.h>

extern "C" BdUpnpConfig *BdInitSocketRouterConfig(BdUpnpConfig *);
extern "C" bdSocket *BdConstructSocket(bdSocket *);
extern "C" void BdDestroySocket(bdSocket *);
extern "C" BdNetAddress *BdInitAddress(BdNetAddress *);
extern "C" BdSocketAddress *BdInitPlatformAddress(BdSocketAddress *);
extern "C" BdSocketAddress *BdConstructInetAddr(BdSocketAddress *);
extern "C" BdNetAddress *BdCopyAddr(BdNetAddress *, const BdNetAddress *);
extern "C" BdNetAddress *BdConstructAddrWithPort(BdNetAddress *, const BdSocketAddress *, unsigned short);
extern "C" void BdDestroyLobbyAddress(void *);

namespace
{
struct Device
{
	unsigned state;
	bool shutdownRequested;
	unsigned shutdownType;
	unsigned portStatus;
	BdNetAddress deviceAddr;
	BdNetArray<BdSocketAddress> *localAddrs;
	BdSocketAddress localConnectedAddr;
	BdStreamSocket streamSocket;
	bool isIp;
	BdUpnpConfig config;
	unsigned short gamePort;
	alignas(4) BdSocketAddress externalDeviceAddr;
	char requestBuffer[2048];
	unsigned requestSize;
	char readBuffer[6144];
	unsigned bytesReceived;
	char fetchLocation[64];
	char controlURL[128];
	unsigned long long connectTimer, responseTimer;
};

struct Upnp
{
	unsigned state;
	unsigned short gamePort;
	BdNetArray<BdSocketAddress> *localAddrs;
	BdUpnpConfig config;
	bdSocket discoverySocket;
	char readBuffer[1025];
	unsigned bytesReceived;
	Device device, cachedDevice;
	unsigned long long discoveryTimer;
	unsigned numDiscoveryAttempts;
	bool shutdownRequested;
};

static_assert(__builtin_offsetof(Device, config) == 0x12c);
static_assert(__builtin_offsetof(Device, externalDeviceAddr) == 0x1d0);
static_assert(__builtin_offsetof(Device, requestSize) == 0xa54);
static_assert(__builtin_offsetof(Device, bytesReceived) == 0x2258);
static_assert(sizeof(Device) == 0x2330);
static_assert(__builtin_offsetof(Upnp, device) == 0x4c8);
static_assert(__builtin_offsetof(Upnp, discoveryTimer) == 0x4b28);
}

extern "C" Device *BdConstructUpnpDevice(Device *self)
{
	self->state = 0;
	self->shutdownRequested = false;
	self->portStatus = 0;
	BdInitAddress(&self->deviceAddr);
	self->localAddrs = nullptr;
	BdConstructInetAddr(&self->localConnectedAddr);
	BdStreamSocketConstruct(&self->streamSocket);
	self->isIp = true;
	BdInitSocketRouterConfig(&self->config);
	self->gamePort = 0;
	BdConstructInetAddr(&self->externalDeviceAddr);
	self->requestSize = 0;
	self->bytesReceived = 0;
	self->connectTimer = self->responseTimer = 0;
	return self;
}

extern "C" void BdDestroyUpnpDevice(Device *self)
{
	BdDestroyLobbyAddress(&self->externalDeviceAddr);
	BdDestroyLobbyAddress(&self->config.gatewayAddr);
	BdDestroyLobbyAddress(&self->localConnectedAddr);
	BdDestroyLobbyAddress(&self->deviceAddr);
}

extern "C" Upnp *BdConstructUpnp(Upnp *self)
{
	self->state = 0;
	self->gamePort = 0;
	self->localAddrs = nullptr;
	BdInitSocketRouterConfig(&self->config);
	BdConstructSocket(&self->discoverySocket);
	self->bytesReceived = 0;
	BdConstructUpnpDevice(&self->device);
	BdConstructUpnpDevice(&self->cachedDevice);
	self->discoveryTimer = 0;
	self->numDiscoveryAttempts = 0;
	self->shutdownRequested = false;
	return self;
}

extern "C" void BdDestroyUpnp(Upnp *self)
{
	BdDestroyUpnpDevice(&self->cachedDevice);
	BdDestroyUpnpDevice(&self->device);
	BdDestroySocket(&self->discoverySocket);
	BdDestroyLobbyAddress(&self->config.gatewayAddr);
}

extern "C" unsigned BdUpnpGetDeviceState(const Device *self)
{
	return self->state;
}

extern "C" unsigned BdUpnpDeviceGetPortStatus(const Device *self)
{
	return self->portStatus;
}

extern "C" unsigned BdUpnpGetPortStatus(const Upnp *self)
{
	return BdUpnpGetDeviceState(&self->device) == 18 ? BdUpnpDeviceGetPortStatus(&self->device) : 0;
}

extern "C" bool BdUpnpIsRunning(const Upnp *self)
{
	return self->state && self->state != 6 && self->state != 7;
}

extern "C" BdNetAddress *BdUpnpDeviceGetDeviceAddr(const Device *self, BdNetAddress *address)
{
	return BdCopyAddr(address, &self->deviceAddr);
}

extern "C" BdNetAddress *BdUpnpDeviceGetExternalAddr(const Device *self, BdNetAddress *address)
{
	return BdConstructAddrWithPort(address, &self->externalDeviceAddr, self->gamePort);
}

extern "C" bool BdInetAddrIsValid(const BdSocketAddress *self)
{
	BdSocketAddress invalid;
	BdInitPlatformAddress(&invalid);
	unsigned value, sentinel;
	memcpy(&value, self->address, sizeof(value));
	memcpy(&sentinel, invalid.address, sizeof(sentinel));
	return value != sentinel;
}

extern "C" bool BdUpnpGetExternalAddr(const Upnp *self, BdNetAddress *out)
{
	BdNetAddress address;
	BdUpnpDeviceGetExternalAddr(&self->device, &address);
	memcpy(out, &address, sizeof(address));
	BdDestroyLobbyAddress(&address);
	return BdInetAddrIsValid(&out->socketAddress);
}
#endif
