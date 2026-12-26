#include "client/client.h"
#include "ui/ui_server_store.h"
#include "ui/ui_main_store.h"
#include "ui/ui_register_dvars.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#define MS __attribute__((ms_abi))

void UI_StartServerRefresh(LocalClientNum_t, int);
void UI_BuildServerDisplayList(LocalClientNum_t, uiInfo_s *, int);
clientStatic_t cls;
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
const dvar_t *ui_netSource, *cl_motdString;
int s_displayedServerCount;
extern "C"
{
uiInfo_s store_uiRefresh_info;
const dvar_t *ui_lastServerRefresh[5] __asm__("ui_lastServerRefresh_0");
#ifdef T6_STORE_SP
serverStatus_s campaign_serverStatus;
#endif
}
#ifndef T6_STORE_SP
sharedUiInfo_t sharedUiInfo;
#endif

namespace
{
dvar_t refresh[5], source, motd;
unsigned trace;
qtime_s now;
char formatted[256];
void event(unsigned v) { trace = trace * 65599 + v; }
void text(const char *s)
{
	event(251);
	while (*s) event((unsigned char)*s++);
}
}

extern "C" int MS ToInt(const char *s) { return std::atoi(s); }
extern "C" long long MS Time(long long *) { event(10); return 1640995200; }
extern "C" long long _time64(long long *t) { return Time(t); }
extern "C" void MS LocalTime(int t, qtime_s *out, bool local)
{
	event(t); event(local);
	*out = now;
}
void Com_RealTimeFromTime(int t, qtime_s *out, bool local) { LocalTime(t, out, local); }
extern "C" const char *MS Translate(const char *s)
{
	text(s);
	return "translated";
}
const char *UI_SafeTranslateString(const char *s) { return Translate(s); }
extern "C" char *MS Format(const char *fmt, const char *s, unsigned long long x, int y, int h, int m)
{
	if (std::strstr(fmt, "%i"))
		std::snprintf(formatted, sizeof(formatted), fmt, s, (int)x, y, h, m);
	else
		std::snprintf(formatted, sizeof(formatted), fmt, s, (const char *)x);
	return formatted;
}
char *va(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	std::vsnprintf(formatted, sizeof(formatted), fmt, ap);
	va_end(ap);
	return formatted;
}
extern "C" void MS Set(const dvar_t *d, const char *s)
{
	event(11); event(d - refresh); text(s);
}
void Dvar_SetString(const dvar_t *d, const char *s) { Set(d, s); }
extern "C" void MS Reset(int net) { event(12); event(net); }
void LAN_ResetPings(int net) { Reset(net); }
extern "C" void MS Mark(int net, int index, int dirty) { event(13); event(net); event(index); event(dirty); }
void LAN_MarkServerDirty(int net, int index, int dirty) { Mark(net, index, dirty); }
extern "C" void MS Execute(LocalClientNum_t c, ControllerIndex_t i, itemDef_s *item, const char *s, bool remote)
{
	event(14); event(c); event(i); event(item != nullptr); text(s); event(remote);
}
void Cmd_ExecuteSingleCommand(LocalClientNum_t c, ControllerIndex_t i, itemDef_s *item, const char *s, bool remote)
{
	Execute(c, i, item, s, remote);
}
extern "C" void MS Select(LocalClientNum_t c, UiContext *dc, menuDef_t *, int feeder, int index, const char *name)
{
	event(15); event(c); event(dc->realTime); event(feeder); event(index); event(name != nullptr);
}
void Menu_SetFeederSelection(LocalClientNum_t c, UiContext *dc, menuDef_t *menu, int feeder, int index, const char *name)
{
	Select(c, dc, menu, feeder, index, name);
}
extern "C" void MS Info(int net, int index, char *out)
{
	event(16); event(net); event(index);
	std::sprintf(out, "%i", index);
}
void LAN_GetServerInfo(int net, int index, char *out, int) { Info(net, index, out); }
extern "C" const char *MS Value(const char *info, const char *key)
{
	text(key);
	if (!std::strcmp(key, "clients")) return std::atoi(info) % 2 ? "15" : "2";
	return std::atoi(info) % 3 ? "127.0.0.1" : "000.000.000.000:123";
}
const char *Info_ValueForKey(const char *s, const char *k) { return Value(s, k); }
extern "C" int MS Compare(int net, int key, int dir, int a, int b)
{
	event(17); event(net); event(key); event(dir); event(a); event(b);
	return (a > b) - (a < b);
}
int LAN_CompareServers(int net, int key, int dir, int a, int b) { return Compare(net, key, dir, a, b); }

extern "C" int CheckRefresh(char *image, const unsigned *layout, void *fn, unsigned op, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&](unsigned n) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) % n; };
	auto &status = UI_ServerList();
	auto &ui = store_uiRefresh_info;
	auto &original = *(serverStatus_s *)(image + layout[0]);
	auto &client = *(clientStatic_t *)(image + layout[1]);
	auto &info = *(uiInfo_s *)(image + layout[2]);
	auto &count = *(int *)(image + layout[3]);
	now = {0, (int)next(60), (int)next(24), (int)next(28) + 1, (int)next(12), (int)next(150), 0, 0, 0};
	ui.uiDC.realTime = info.uiDC.realTime = seed % 199 ? (int)next(10000) : 0x7ffffffe;
	std::memset(&status, 0, sizeof(status));
	status.numDisplayServers = next(16);
	status.sortKey = next(6);
	status.sortDir = next(2);
	status.currentServer = (int)next(7) - 1;
	status.nextDisplayRefresh = next(10000);
	status.motdLen = next(12);
	status.motdWidth = 7;
	status.numPlayersOnServers = next(99);
	count = s_displayedServerCount = next(23);
	original = status;
	client.numlocalservers = cls.numlocalservers = seed % 5 ? next(26) : 0;
#ifdef T6_STORE_SP
	auto &servers = cls.campaignLocalServers;
	auto &other = client.campaignLocalServers;
#else
	auto &servers = cls.localServers;
	auto &other = client.localServers;
#endif
	for (auto &server : servers)
	{
		server.dirty = next(2);
		server.ping = (short)((int)next(10) - 2);
	}
	std::memcpy(other, servers, sizeof(servers));
	auto &state = clientGameStates[0];
	state.localClientNum = next(2) ? LOCAL_CLIENT_0 : INVALID_LOCAL_CLIENT;
	state.controllerIndex = CONTROLLER_INDEX_0;
	*(ClientGameState *)(image + layout[4]) = state;
	source.type = DVAR_TYPE_INT;
	source.current.integer = next(2) ? 0 : next(5);
	*(const dvar_t **)(image + layout[5]) = ui_netSource = seed % 17 ? &source : nullptr;
	motd.type = DVAR_TYPE_STRING;
	motd.current.string = next(2) ? "message" : "";
	*(const dvar_t **)(image + layout[6]) = cl_motdString = seed % 9 ? &motd : nullptr;
	for (int i = 0; i < 5; ++i)
		((const dvar_t **)(image + layout[7]))[i] = ui_lastServerRefresh[i] = &refresh[i];
	const int force = (int)next(5) - 1;
	trace = 0;
	if (!op)
		((void (MS *)(LocalClientNum_t, int))fn)(LOCAL_CLIENT_0, force);
	else
		((void (MS *)(LocalClientNum_t, uiInfo_s *, int))fn)(LOCAL_CLIENT_0, &info, force);
	const auto events = trace;
	trace = 0;
	if (!op)
		UI_StartServerRefresh(LOCAL_CLIENT_0, force);
	else
		UI_BuildServerDisplayList(LOCAL_CLIENT_0, &ui, force);
	if (trace != events) return 1;
	if (count != s_displayedServerCount) return 2;
	if (std::memcmp(other, servers, sizeof(servers))) return 3;
	return std::memcmp(&original, &status, sizeof(status)) ? 4 : 0;
}
