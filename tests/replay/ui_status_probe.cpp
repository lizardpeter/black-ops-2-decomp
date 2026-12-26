#include "universal/q_shared.h"
#include "ui/ui_main_store.h"
#include <cstring>
#define MS __attribute__((ms_abi))

extern "C" { uiInfo_s store_uiRefresh_info; }
char g_currentMapLoadName[64], s_gametype[64];
void UI_UpdateTime(LocalClientNum_t, int);
void UI_FormatStringWithCommas(char *, int, unsigned long long);
#ifndef T6_STORE_SP
void UI_SetMap(const char *, const char *);

static int calls;
extern "C" bool MS ExitAfterConnectPaths()
{
	++calls;
	return false;
}
bool G_ExitAfterConnectPaths() { return ExitAfterConnectPaths(); }
#endif

extern "C" int CheckStatus(void *original, unsigned char *info, char *map, char *game, unsigned op, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&]() { rng = rng * 1664525u + 1013904223u; return rng; };
	switch (op)
	{
	case 0:
	{
		auto &ui = store_uiRefresh_info;
		ui.uiDC.FPS = next() / 7.f;
		ui.uiDC.realTime = (int)next();
		ui.timeIndex = seed % 61 == 0 ? 0x7fffffff : (int)((next() >> 8) % 32);
		for (int &t : ui.previousTimes)
			t = seed % 7 ? (int)next() : 0;
		const int now = seed % 7 ? (int)next() : ui.uiDC.realTime;
		std::memcpy(info, &ui, sizeof(ui));
		((void (MS *)(LocalClientNum_t, int))original)(LOCAL_CLIENT_0, now);
		UI_UpdateTime(LOCAL_CLIENT_0, now);
		return std::memcmp(info, &ui, sizeof(ui));
	}
	case 1:
	{
		unsigned long long values[] = {0, 1, 123, 1000, 1234567, ~0ull, (unsigned long long)next() << 32 | next()};
		auto value = values[seed % 7];
		// Provide the storage the implementation needs even when the advertised length is smaller.
		char a[40], b[40];
		std::memset(a, 0x55, sizeof(a));
		std::memset(b, 0x55, sizeof(b));
		const int size = (int)(next() % 36) - 2;
		((void (MS *)(char *, int, unsigned long long))original)(seed % 41 ? a : nullptr, size, value);
		UI_FormatStringWithCommas(seed % 41 ? b : nullptr, size, value);
		return std::memcmp(a, b, sizeof(a));
	}
#ifndef T6_STORE_SP
	case 2:
	{
		char mapname[96], gametype[96];
		std::memset(mapname, 'm', sizeof(mapname));
		std::memset(gametype, 'g', sizeof(gametype));
		mapname[(next() >> 8) % 96] = 0;
		gametype[(next() >> 8) % 96] = 0;
		const char *type = seed % 13 ? gametype : nullptr;
		std::memset(map, 0x55, 64);
		std::memset(game, 0x55, 64);
		std::memset(g_currentMapLoadName, 0x55, 64);
		std::memset(s_gametype, 0x55, 64);
		calls = 0;
		((void (MS *)(const char *, const char *))original)(mapname, type);
		const int expected = calls;
		calls = 0;
		UI_SetMap(mapname, type);
		return calls != expected || std::memcmp(map, g_currentMapLoadName, 64) || std::memcmp(game, s_gametype, 64);
	}
#endif
	default:
		return -1;
	}
}
