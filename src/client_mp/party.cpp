// client_mp/party.cpp (CoDMPServer_PC: party.obj)
//
// The lobby and party. So far the changelist warning's test.
#define T6_SOURCE "client_mp/party.cpp"

#include "client_mp/party.h"
#include "qcommon/qcommon.h"

int Com_GetChangelist();

// 00517FC0  client_mp/party.cpp:4004 (Store MP 1401CBFE0, which inlines Com_GetChangelist: 0)
// Whether the party's host runs a build whose changelist is further from ours than party_maxChangeListDiff.
bool Party_ShouldDisplayChangelistWarning(PartyData_s *party)
{
	if (!party->inParty)
		return false;
	const int diff = Com_GetChangelist() - party->hostChangelist;
	return (diff < 0 ? -diff : diff) > Dvar_GetInt(party_maxChangeListDiff);
}
