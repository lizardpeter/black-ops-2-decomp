#include "client/client.h"
#include "ui/ui.h"
#include "ui/ui_register_dvars.h"
#include "universal/dvar.h"
#include <initializer_list>
#include <cstdlib>
#include <cstring>
#define MS __attribute__((ms_abi))

void UI_ClearDisplayedServers();
int UI_BinaryServerInsertion(int, int);
int UI_ServersQsortCompare(const void *, const void *);
clientStatic_t cls;
const dvar_t *ui_netSource;
#ifdef T6_STORE_SP
extern "C" { serverStatus_s campaign_serverStatus; }
#else
sharedUiInfo_t sharedUiInfo;
#endif

static unsigned trace;
extern "C" int MS ToInt(const char *s) { return std::atoi(s); }
extern "C" int MS Compare(int source, int sort, int direction, int a, int b)
{
	for (int x : {source, sort, direction, a, b})
		trace = trace * 65599 + x;
	const int order = (a > b) - (a < b);
	return direction ? -order : order;
}
int LAN_CompareServers(int source, int sort, int direction, int a, int b)
{
	return Compare(source, sort, direction, a, b);
}
extern "C" int CheckServer(void *fn, serverStatus_s *original, clientStatic_t *client, const dvar_t **source,
                           unsigned op, unsigned seed)
{
#ifdef T6_STORE_SP
	auto &status = campaign_serverStatus;
#else
	auto &status = sharedUiInfo.serverStatus;
#endif
	unsigned rng = seed;
	auto next = [&](unsigned n) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) % n; };
	dvar_t d{};
	switch (seed % 5)
	{
	case 0: d.type = DVAR_TYPE_INT; d.current.integer = (int)next(5) - 1; break;
	case 1: d.type = DVAR_TYPE_ENUM; d.current.integer = next(4); break;
	case 2: d.type = DVAR_TYPE_BOOL; d.current.enabled = next(2); break;
	case 3: d.type = DVAR_TYPE_FLOAT; d.current.value = (int)next(6) - 1.5f; break;
	case 4: d.type = DVAR_TYPE_STRING; d.current.string = next(2) ? "1" : "0"; break;
	}
	*source = ui_netSource = seed % 13 ? &d : nullptr;
	client->numlocalservers = cls.numlocalservers = next(129);
	std::memset(&status, 0x55, sizeof(status));
	status.sortDir = next(2);
	status.sortKey = next(9);
	status.currentServer = (int)next(128) - 1;
	status.numDisplayServers = seed % 17 ? (int)next(128) : seed % 2 ? 0 : -1;
	for (int i = 0; i < status.numDisplayServers; ++i)
		status.displayServers[i] = (status.sortDir ? 128 - i : i) * 2;
	std::memcpy(original, &status, sizeof(status));
	int a = (int)next(300) - 20, b = next(256);
	if (!(seed % 9))
		b = a;
	int expected = 0, actual = 0;
	trace = 0;
	if (!op)
		((void (MS *)())fn)();
	else if (op == 1)
		expected = ((int (MS *)(int, int))fn)(a, b);
	else
		expected = ((int (MS *)(const void *, const void *))fn)(&a, &b);
	const unsigned events = trace;
	trace = 0;
	if (!op)
		UI_ClearDisplayedServers();
	else if (op == 1)
		actual = UI_BinaryServerInsertion(a, b);
	else
		actual = UI_ServersQsortCompare(&a, &b);
	if (expected != actual) return 1;
	if (trace != events) return 2;
	return std::memcmp(original, &status, sizeof(status)) ? 3 : 0;
}
