#pragma once

#include "demonware/bd_platform_socket.h"

template <typename T> struct BdNetArray
{
	T *data;
	unsigned capacity;
	unsigned size;
};

struct alignas(4) BdNetAddress
{
	BdSocketAddress socketAddress;
	unsigned short port;
};

// CoDMPServer_PC bdUPnPConfig with the Store's larger gateway address.
struct BdUpnpConfig
{
	float discoveryTimeout;
	float responseTimeout;
	float connectTimeout;
	unsigned runMode;
	unsigned discoveryRetries;
	bool disabled;
	unsigned char padding[3];
	BdSocketAddress gatewayAddr;
	bool onlyUseGateway;
};

struct BdSocketRouterConfig
{
	bool ignoreConnectionReset;
	float dtlsAssociationReceiveTimeout;
	unsigned maxConnectionResets;
	bool simulateNat;
};

static_assert(__builtin_offsetof(BdNetAddress, port) == 0x84);
static_assert(__builtin_offsetof(BdUpnpConfig, gatewayAddr) == 0x18);
static_assert(__builtin_offsetof(BdUpnpConfig, onlyUseGateway) == 0x9c);
static_assert(sizeof(BdUpnpConfig) == 0xa0);
static_assert(__builtin_offsetof(BdSocketRouterConfig, simulateNat) == 0xc);
static_assert(sizeof(BdSocketRouterConfig) == 0x10);

struct BdNetStartParams
{
	bool online;
	unsigned short gamePort;
	void *socket;
	BdNetArray<void *> discoveryHosts;
	unsigned short discoveryPort;
	BdNetArray<BdSocketAddress> localAddresses;
	BdNetAddress publicAddress;
	unsigned discoveryRetries;
	float discoveryTimeout;
	BdUpnpConfig upnpConfig;
	bool bindAny;
	unsigned localNatType;
	BdSocketRouterConfig routerConfig;
};

extern "C" BdNetStartParams *BdInitNetStartParams(BdNetStartParams *params);
void BdInitNetStartParamsImpl(BdNetStartParams *params);
