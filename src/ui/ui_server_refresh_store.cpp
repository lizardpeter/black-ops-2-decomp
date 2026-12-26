// ui/ui_server.cpp: starting the server browser and rebuilding the visible list.
#define T6_SOURCE "ui/ui_server.cpp"
#ifdef T6_STORE
#include "client/client.h"
#include "game/g_scr_main_store.h"
#include "ui/ui_main_store.h"
#include "ui/ui_register_dvars.h"
#include "ui/ui_server_store.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"
#include <stdlib.h>
#include <string.h>

extern "C" long long _time64(long long *timer);
extern "C" const dvar_t *ui_lastServerRefresh[5] __asm__("ui_lastServerRefresh_0");
extern const dvar_t *cl_motdString;
extern int s_displayedServerCount;  // name made up
void Dvar_SetString(const dvar_t *, const char *);
void Com_RealTimeFromTime(int time, qtime_s *qtime, bool local);
void Cmd_ExecuteSingleCommand(LocalClientNum_t, ControllerIndex_t, itemDef_s *, const char *, bool);
void Menu_SetFeederSelection(LocalClientNum_t, UiContext *, menuDef_t *, int, int, const char *);
void LAN_MarkServerDirty(int source, int server, int dirty);
void LAN_GetServerInfo(int source, int server, char *info, int size);

#ifdef T6_STORE_SP
// Campaign inlines this and has no pingedTime field.
static void LAN_ResetPings(int source)
{
	if (!source)
		for (CampaignServerInfo &server : cls.campaignLocalServers)
			server.ping = -1;
}
#else
void LAN_ResetPings(int source);
#endif

// CoDMP_X360 82677CA0 (140416260)
void UI_StartServerRefresh(LocalClientNum_t localClientNum, int full)
{
	static const char *const months[] = {
		"EXE_MONTH_ABV_JANUARY", "EXE_MONTH_ABV_FEBRUARY", "EXE_MONTH_ABV_MARCH", "EXE_MONTH_ABV_APRIL",
		"EXE_MONTH_ABV_MAY", "EXE_MONTH_ABV_JUN", "EXE_MONTH_ABV_JULY", "EXE_MONTH_ABV_AUGUST",
		"EXE_MONTH_ABV_SEPTEMBER", "EXE_MONTH_ABV_OCTOBER", "EXE_MONTH_ABV_NOVEMBER", "EXE_MONTH_ABV_DECEMBER"
	};
	const ControllerIndex_t controller = Com_LocalClient_GetControllerIndex(localClientNum);
	const int source = Dvar_GetInt(ui_netSource);
	qtime_s now;
	Com_RealTimeFromTime((int)_time64(nullptr), &now, true);
	const char *date = va("%s %i, %i   %i:%02i", UI_SafeTranslateString(months[now.tm_mon]), now.tm_mday,
	                      now.tm_year + 1900, now.tm_hour, now.tm_min);
	// B1353: an out-of-range source directly indexes the refresh dvar array.
	Dvar_SetString(ui_lastServerRefresh[source], date);
	serverStatus_s &status = UI_ServerList();
	const int &time = store_uiRefresh_info.uiDC.realTime;
	if (!full)
	{
		LAN_ResetPings(Dvar_GetInt(ui_netSource));
		status.refreshActive = 1;
		status.refreshtime = (int)((unsigned)time + 1000);
		return;
	}
	status.refreshActive = 1;
	status.nextDisplayRefresh = (int)((unsigned)time + 1000);
	UI_ClearDisplayedServers();
	LAN_MarkServerDirty(source, -1, 1);
	LAN_ResetPings(source);
	if (!source)
		Cmd_ExecuteSingleCommand(localClientNum, controller, nullptr, "localservers\n", false);
	status.refreshtime = (int)((unsigned)time + (source ? 5000 : 1000));
}

// CoDMP_X360 826778A8 (140415C00)
void UI_BuildServerDisplayList(LocalClientNum_t localClientNum, uiInfo_s *ui, int force)
{
	serverStatus_s &status = UI_ServerList();
	if (!force && ui->uiDC.realTime <= status.nextDisplayRefresh)
		return;
	if (force == 2)
		force = 0;
	I_strncpyz(status.motd, Store_DvarGetString(cl_motdString), sizeof(status.motd));
	if (!status.motd[0])
	{
#ifdef T6_STORE_SP
		const char *build = "COD_T6_S SP";
#else
		const char *build = "COD_T6_S MP";
#endif
		// B1354: the translated fallback has no length check on its copy into motd.
		strcpy(status.motd, va("%s - %s", UI_SafeTranslateString("EXE_COD_MULTIPLAYER"), build));
	}
	const int length = (int)strlen(status.motd);
	if (status.motdLen != length)
	{
		status.motdLen = length;
		status.motdWidth = -1;
	}

	const int source = Dvar_GetInt(ui_netSource);
	if (force)
	{
		s_displayedServerCount = 0;
		UI_ClearDisplayedServers();
		if (status.currentServer >= 0)
			Menu_SetFeederSelection(localClientNum, &ui->uiDC, nullptr, 2, 0, nullptr);
		LAN_MarkServerDirty(source, -1, 1);
	}
	if (!source && !cls.numlocalservers)
	{
		UI_ClearDisplayedServers();
		status.nextDisplayRefresh = (int)((unsigned)ui->uiDC.realTime + 500);
		return;
	}
	const int count = source ? 0 : cls.numlocalservers;
	for (int i = 0; i < count; ++i)
	{
#ifdef T6_STORE_SP
		const auto &servers = cls.campaignLocalServers;
#else
		const auto &servers = cls.localServers;
#endif
		if (i >= 128 || !servers[i].dirty || servers[i].ping <= 0)
			continue;
		char info[1024];
		LAN_GetServerInfo(0, i, info, sizeof(info));
		// B1355: clients count toward the total even if the server address is filtered out.
		status.numPlayersOnServers = (int)((unsigned)status.numPlayersOnServers + atoi(Info_ValueForKey(info, "clients")));
		if (I_strnicmp(Info_ValueForKey(info, "addr"), "000.000.000.000", 15))
		{
			UI_BinaryServerInsertion(i, 0);
			LAN_MarkServerDirty(0, i, 0);
			++s_displayedServerCount;
		}
		else
			LAN_MarkServerDirty(0, i, 0);
	}
	status.refreshtime = ui->uiDC.realTime;
}
#endif
