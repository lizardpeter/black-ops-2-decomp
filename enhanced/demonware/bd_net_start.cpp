#ifdef T6_STORE
#include "demonware/bd_net_start.h"
#include "enhanced/local_demonware.h"
#include "enhanced/online_service.h"

#include <string.h>

extern "C" void BdParseSocketAddress(BdSocketAddress *, const char *);

extern "C" BdNetStartParams *BdInitNetStartParams(BdNetStartParams *params)
{
	BdInitNetStartParamsImpl(params);
	// The native public-address override keeps the normal UDP setup and
	// lets bdNet finish without asking a STUN server for its address.
	BdParseSocketAddress(&params->publicAddress, "127.0.0.1");
	// With an online server, the address it sees this machine at, for other players to connect to.
	unsigned address;
	if (OnlineService_PublicAddress(address))
		memcpy(params->publicAddress.address, &address, sizeof(address));
	params->publicPort = params->gamePort;
	params->upnpConfig[0] = 0;
	return params;
}
#endif
