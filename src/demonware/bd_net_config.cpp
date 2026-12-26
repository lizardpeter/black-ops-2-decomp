#ifdef T6_STORE
#include "demonware/bd_net_start.h"
#include <windows.h>

extern "C" __declspec(dllimport) int WINAPI inet_pton(int, const char *, void *);

namespace
{
// bdInetAddr constructor (14080BD70) delegates to the platform address
// initializer (1407D0260). Only the IPv4 word and address family change.
void InitInetAddr(BdSocketAddress &address)
{
	constexpr unsigned initial = 0xff00ff00;
	__builtin_memcpy(address.address, &initial, sizeof(initial));
	address.family = 2;
}
}

extern "C" BdSocketAddress *BdParseSocketAddress(BdSocketAddress *address, const char *text)
{
	InitInetAddr(*address);
	// B0930: a failed conversion leaves the initial IPv4 word in place.
	inet_pton(2, text, address->address);
	address->family = 2;
	return address;
}

extern "C" void BdDestroyLobbyAddress(void *address)
{
	auto *socket = static_cast<BdSocketAddress *>(address);
	constexpr unsigned poison = 0xdeadbeef;
	__builtin_memcpy(socket->address, &poison, sizeof(poison));
}

extern "C" BdNetAddress *BdInitAddress(BdNetAddress *address)
{
	InitInetAddr(address->socketAddress);
	address->port = 0;
	return address;
}

// The two existing Store symbols in names.tsv are reversed relative to the
// server PDB types. Keep the symbols for callers and use the actual layouts.
extern "C" BdUpnpConfig *BdInitSocketRouterConfig(BdUpnpConfig *config)
{
	config->discoveryTimeout = 3.0f;
	config->responseTimeout = 10.0f;
	config->connectTimeout = 5.0f;
	config->runMode = 0;
	config->discoveryRetries = 1;
	config->disabled = false;
	InitInetAddr(config->gatewayAddr);
	config->onlyUseGateway = false;
	return config;
}

extern "C" BdSocketRouterConfig *BdInitUpnpConfig(BdSocketRouterConfig *config)
{
	config->ignoreConnectionReset = true;
	config->dtlsAssociationReceiveTimeout = 30.0f;
	config->maxConnectionResets = 10;
	config->simulateNat = false;
	return config;
}
#endif
