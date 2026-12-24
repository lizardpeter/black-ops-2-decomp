// qcommon/net_chan.cpp, Store build
#define T6_SOURCE "qcommon/net_chan.cpp"
#ifdef T6_STORE
#include "qcommon/qcommon.h"
#include "universal/q_shared.h"
#include "t6_static.h"

// 006D1240  qcommon/net_chan.cpp:139 (1403B2170): an address as text, in one buffer for all calls
const char *NET_AdrToString(netadr_t a)
{
	T6_STATIC char s[64] T6_AT("NET_AdrToString", "s");
	Com_sprintf(s, sizeof(s), "unknown");
	if (a.type == NA_LOOPBACK)
		Com_sprintf(s, sizeof(s), "loopback");
	else if (a.type == NA_IP)
		Com_sprintf(s, sizeof(s), "%i.%i.%i.%i:%i:%i (%d)", a.ip[0], a.ip[1], a.ip[2], a.ip[3], BigShort(a.port), a.serverID,
		            a.localNetID);
	return s;
}
#endif
