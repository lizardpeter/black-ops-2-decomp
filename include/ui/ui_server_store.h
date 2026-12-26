// Store server browser: display list and refresh state.
#pragma once
#include "ui/ui.h"
#ifdef T6_STORE
struct qtime_s
{
	int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
};
static_assert(sizeof(qtime_s) == 0x24, "Store calendar");
#ifdef T6_STORE_SP
// Campaign's server list precedes the offset used in MP because the map table differs.
extern "C" serverStatus_s campaign_serverStatus;
#endif

static inline serverStatus_s &UI_ServerList()
{
#ifdef T6_STORE_SP
	return campaign_serverStatus;
#else
	return sharedUiInfo.serverStatus;
#endif
}

void UI_ClearDisplayedServers();
int UI_BinaryServerInsertion(int server, int);
#endif
