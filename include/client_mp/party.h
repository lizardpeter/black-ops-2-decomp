// client_mp/party.h: the lobby and party state (only what the reconstruction reads so far).
#pragma once

#include "universal/dvar.h"

// PartyData_s: 0xB238 bytes on the server. The Store's is larger (g_partyData 142D66F70, g_lobbyData 142D72DE0);
// its Party_ShouldDisplayChangelistWarning (1401CBFE0) reads inParty at +0xA094 and hostChangelist at +0xBDDC.
struct PartyData_s
{
#ifdef T6_STORE
	char pad0[0xA094];
	int inParty;
	char pad1[0xBDDC - 0xA098];
	int hostChangelist;
#else
	char pad0[0x94F4];
	int inParty;
	char pad1[0xB228 - 0x94F8];
	int hostChangelist;
	char pad2[0xB238 - 0xB22C];
#endif
};
#ifdef T6_STORE
static_assert(__builtin_offsetof(PartyData_s, inParty) == 0xA094, "PartyData_s (Store)");
static_assert(__builtin_offsetof(PartyData_s, hostChangelist) == 0xBDDC, "PartyData_s (Store)");
#else
static_assert(sizeof(PartyData_s) == 0xB238, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, inParty) == 0x94F4, "PartyData_s");
static_assert(__builtin_offsetof(PartyData_s, hostChangelist) == 0xB228, "PartyData_s");
#endif

extern PartyData_s g_lobbyData;
extern PartyData_s g_partyData;
extern const dvar_t *party_maxChangeListDiff;

bool Party_ShouldDisplayChangelistWarning(PartyData_s *party);
