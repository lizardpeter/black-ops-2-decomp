// ui/ui_server.cpp: Store server browser display list and ordering.
#define T6_SOURCE "ui/ui_server.cpp"
#ifdef T6_STORE
#include "client/client.h"
#include "ui/ui_server_store.h"
#include "ui/ui_register_dvars.h"
#include "universal/dvar.h"
#include <string.h>

int LAN_CompareServers(int source, int sortKey, int sortDir, int server1, int server2);

// CoDMP_X360 82677410 (140415970)
void UI_ClearDisplayedServers()
{
	serverStatus_s &status = UI_ServerList();
	status.numDisplayServers = 0;
	status.numPlayersOnServers = 0;
	status.serverCount = Dvar_GetInt(ui_netSource) == 0 ? cls.numlocalservers : 0;
	memset(status.displayServersFriendNameInd, 0, sizeof(status.displayServersFriendNameInd));
}

// CoDMP_X360 82677478, inlined in the Store
static void UI_InsertServerIntoDisplayList(int server, int position)
{
	serverStatus_s &status = UI_ServerList();
	if (position < 0 || position > status.numDisplayServers)
		return;
	if (position < status.currentServer && status.numDisplayServers)
		++status.currentServer;
	// B1352: shifting starts at the incremented count, one past the new last element.
	++status.numDisplayServers;
	for (int i = status.numDisplayServers; i > position; --i)
		status.displayServers[i] = status.displayServers[i - 1];
	status.displayServers[position] = server;
}

// CoDMP_X360 82677758 (140415A20). The Store uses the first argument only.
int UI_BinaryServerInsertion(int server, int)
{
	const int source = Dvar_GetInt(ui_netSource);
	const serverStatus_s &status = UI_ServerList();
	int offset = 0, result = 0;
	int remaining = status.numDisplayServers;
	while (remaining > 0)
	{
		const int half = remaining / 2;
		const int middle = offset + half;
		result = LAN_CompareServers(source, status.sortKey, status.sortDir, server, status.displayServers[middle]);
		if (!result)
		{
			UI_InsertServerIntoDisplayList(server, middle);
			return middle;
		}
		if (result > 0)
			offset = middle;
		remaining -= half;
		if (!half)
			break;
	}
	const int position = offset + (result > 0);
	UI_InsertServerIntoDisplayList(server, position);
	return position;
}

// CoDMP_X360 82677F58 (140416470)
int UI_ServersQsortCompare(const void *arg1, const void *arg2)
{
	const serverStatus_s &status = UI_ServerList();
	return LAN_CompareServers(Dvar_GetInt(ui_netSource), status.sortKey, status.sortDir,
	                          *static_cast<const int *>(arg1), *static_cast<const int *>(arg2));
}
#endif
