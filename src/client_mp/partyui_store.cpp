// client_mp/partyui.cpp (CoDMPServer_PC: partyui.obj), the Store build's functions.
#ifdef T6_STORE
#define T6_SOURCE "client_mp/partyui.cpp"

#include "t6_static.h"
#include "universal/q_shared.h"

T6_STATIC char changedName[128] T6_AT("PartyUI_NameWithClan", "changedName");

// 00533DE0  client_mp/partyui.cpp:538 (1401F54E0): the name with its clan tag before it, in a static buffer. The Store
// build has no special look for the validated elite tags the first argument was for.
const char *PartyUI_NameWithClan(int clanAbbrev_IsEliteValidated, const char *clanAbbrev, const char *gamertag)
{
	char playerName[42];
	I_strncpyz(playerName, *clanAbbrev ? va("[%s]%s", clanAbbrev, gamertag) : gamertag, sizeof(playerName));
	I_strncpyz(changedName, playerName, sizeof(changedName));
	return changedName;
}
#endif
