#ifdef T6_STORE
#include "demonware/bd_net_start.h"
#include "enhanced/local_demonware.h"
#include "enhanced/online_service.h"

#include <string.h>

extern "C" BdSocketAddress *BdParseSocketAddress(BdSocketAddress *, const char *);

extern "C" BdNetStartParams *BdInitNetStartParams(BdNetStartParams *params)
{
	BdInitNetStartParamsImpl(params);
	unsigned address, introducer;
	const bool online = OnlineService_PublicAddress(address);
	// The online server answers what Demonware's own did: which address this machine's router gives the game's packets,
	// how strict the router is, and who wants to connect. The native networking asks it (bd_platform_socket.cpp has its
	// address), and introduces players through it.
	if (OnlineService_Introducer(introducer, params->discoveryPort))
	{
		params->routerConfig.ignoreConnectionReset = false;
		return params;
	}
	// The native public-address override keeps the normal UDP setup and
	// lets bdNet finish without asking a STUN server for its address.
	BdParseSocketAddress(&params->publicAddress.socketAddress, "127.0.0.1");
	// With an online server, the address it sees this machine at, for other players to connect to.
	if (online)
		memcpy(params->publicAddress.socketAddress.address, &address, sizeof(address));
	params->publicAddress.port = params->gamePort;
	params->routerConfig.ignoreConnectionReset = false;
	return params;
}
#endif
