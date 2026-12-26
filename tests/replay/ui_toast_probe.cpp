#include "universal/q_shared.h"
#include "ui/ui_main_store.h"
#include "ui_command_fixture.h"
#include <cstdlib>
#include <cstring>
#define MS __attribute__((ms_abi))

void UI_OpenToastPopup(int, LocalClientNum_t, const char *, const char *);
void UI_OpenToastPopup_f();
void UI_FadeItem_f();
extern "C" { uiInfo_s store_uiRefresh_info; }
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];

namespace
{
ClientGameState *states;
menuDef_t menu;
itemDef_s items[2];
bool found;
unsigned ticks, calls;
}

extern "C" int MS ToInt(const char *s) { return std::atoi(s); }
extern "C" int MS Clock() { return (int)(ticks += 13); }
int Sys_Milliseconds() { return Clock(); }
extern "C" itemDef_s *MS Find(menuDef_t *parent, const char *name)
{
	calls = calls * 7 + (parent == &menu && name == args.argv[args.nesting][2] ? 1 : 2);
	return found ? items + 1 : nullptr;
}
itemDef_s *Menu_FindItemByName(menuDef_t *parent, const char *name) { return Find(parent, name); }

extern "C" int ToastStart(unsigned offset, ClientGameState *original)
{
	states = original;
	return StartCommands(offset);
}

extern "C" int CheckToast(void *fn, uiInfo_s *info, unsigned op, unsigned seed)
{
	char longText[320];
	std::memset(longText, 'x', sizeof(longText));
	longText[sizeof(longText) - 1] = 0;
	const char *options[] = {"out", "OuT", "in", "", "sample", longText};
	const char *times[] = {"30", "-10", "123abc", "0", " 7", ""};
	const char *argv[6];
	menuDef_t expected;
	itemDef_s expectedItems[2];
	unsigned time = 0, trace = 0;
	for (int pass = 0; pass < 2; ++pass)
	{
		unsigned rng = seed;
		auto next = [&](unsigned n) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) % n; };
		int n = args.nesting = next(8);
		for (auto &arg : argv)
			arg = options[next(6)];
		argv[4] = times[next(6)];
		args.argv[n] = argv;
		args.argc[n] = next(7);
		args.itemDef[n] = next(8) ? items : nullptr;
		states[0].localClientNum = clientGameStates[0].localClientNum = LOCAL_CLIENT_0;
		states[0].uiContextIndex = clientGameStates[0].uiContextIndex = UI_CONTEXT_0;
		found = next(2);
		ticks = next(100000);
		calls = 0;
		auto *ui = pass ? &store_uiRefresh_info : info;
		std::memset(ui, 'a', sizeof(*ui));
		ui->uiDC.menuToastPopupMenu = &menu;
		std::memset(&menu, 0, sizeof(menu));
		menu.window.dynamicFlags[0] = next(1 << 23);
		menu.openSlideSpeed = (int)next(201) - 40;
		menu.openSlideDirection = (int)next(6) - 1;
		menu.openFadingTime = (int)next(201) - 40;
		std::memset(items, 0, sizeof(items));
		items[0].parent = &menu;
		for (auto &item : items)
			item.window.dynamicFlags[0] = next(1 << 22);
		const char *title = next(8) ? argv[2] : nullptr;
		const char *desc = next(8) ? argv[3] : nullptr;
		if (!pass)
		{
			if (op == 0)
				((void (MS *)(int, LocalClientNum_t, const char *, const char *))fn)(0, LOCAL_CLIENT_0, title, desc);
			else
				((void (MS *)())fn)();
			std::memcpy(&expected, &menu, sizeof(menu));
			std::memcpy(expectedItems, items, sizeof(items));
			time = ticks;
			trace = calls;
		}
		else if (op == 0)
			UI_OpenToastPopup(0, LOCAL_CLIENT_0, title, desc);
		else if (op == 1)
			UI_OpenToastPopup_f();
		else
			UI_FadeItem_f();
	}
	return ticks != time || calls != trace || std::memcmp(expectedItems, items, sizeof(items)) ||
	       std::memcmp(&expected, &menu, sizeof(menu)) || std::memcmp(info, &store_uiRefresh_info, sizeof(*info));
}
