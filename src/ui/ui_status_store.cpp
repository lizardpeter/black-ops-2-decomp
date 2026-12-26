// ui/ui_main.cpp and ui_mp/ui_main_mp.cpp, Store builds. Frame statistics and map information.
#define T6_SOURCE "ui/ui_main.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include "ui/ui_main_store.h"

static_assert(offsetof(UiContext, FPS) == 0x28, "UiContext::FPS");
#ifdef T6_STORE_SP
static_assert(offsetof(uiInfo_s, timeIndex) == 0x4140 && offsetof(uiInfo_s, previousTimes) == 0x4144,
              "Campaign frame timer");
#else
static_assert(offsetof(uiInfo_s, timeIndex) == 0x4138 &&
              offsetof(uiInfo_s, previousTimes) == 0x413C, "Store frame timer");
#endif

// 00710660  ui/ui_main.cpp:1288 (1403FD000)
void UI_UpdateTime(LocalClientNum_t, int realtime)
{
	uiInfo_s &ui = store_uiRefresh_info;
	ui.uiDC.frameTime = (int)((unsigned)realtime - (unsigned)ui.uiDC.realTime);
	ui.uiDC.realTime = realtime;
	// B1331: the signed remainder can be negative once timeIndex wraps.
	ui.previousTimes[ui.timeIndex % 4] = ui.uiDC.frameTime;
	ui.timeIndex = (int)((unsigned)ui.timeIndex + 1);
	if (ui.timeIndex > 4)
	{
		const int total = (int)((unsigned)ui.previousTimes[0] + ui.previousTimes[1] + ui.previousTimes[2] +
		                        ui.previousTimes[3]);
		ui.uiDC.FPS = (float)(4000 / (total ? total : 1));
	}
}

// 007113A0  ui/ui_main.cpp:2678 (1403FF670)
void UI_FormatStringWithCommas(char *outputString, int, unsigned long long value)
{
	// B1332: the size argument is ignored, even when zero. The largest value needs 27 bytes.
	if (!outputString)
		return;
	char *end = outputString;
	int comma = 3;
	do
	{
		if (!comma--)
		{
			*end++ = ',';
			comma = 2;
		}
		*end++ = (char)('0' + value % 10);
		value /= 10;
	} while (value);
	*end = 0;
	while (outputString < end)
	{
		const char ch = *outputString;
		*outputString++ = *--end;
		*end = ch;
	}
}

#ifndef T6_STORE_SP
extern char g_currentMapLoadName[64];
extern char s_gametype[64];
bool G_ExitAfterConnectPaths();

// 00717290  ui_mp/ui_main_mp.cpp:414 (140404DA0)
void UI_SetMap(const char *mapname, const char *gametype)
{
	I_strncpyz(g_currentMapLoadName, mapname, sizeof(g_currentMapLoadName));
	I_strncpyz(s_gametype, gametype, sizeof(s_gametype));
	// B1333: the copy handles null, but this final check assumes a map name.
	if (*mapname)
		G_ExitAfterConnectPaths();
}
#endif
#endif
