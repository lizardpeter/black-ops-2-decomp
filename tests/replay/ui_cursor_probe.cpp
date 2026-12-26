#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "ui/ui_shared.h"
#include <cstring>
#include <cstdlib>
#define MS __attribute__((ms_abi))
int UI_MapCountByGameType();
void UI_OverrideCursorPos(LocalClientNum_t, UIContextIndex_t, itemDef_s *);
int numGametypes;
sharedUiInfo_t sharedUiInfo;
const dvar_t *ui_currentNetMap, *store_uiGameTypeIndex;

namespace
{
struct State
{
	listBoxDef_s list;
	int count, view, used;
	struct Call { int op, client, matched; float id; } calls[3];
};
State out, expected;
itemDef_s item;
focusItemDef_s focus;
textDef_s text;
MenuRow rows[16];
MenuCell cells[16][16];
dvar_t current;
int MS Count(LocalClientNum_t client, UIContextIndex_t, float id, listBoxDef_s *list)
{
	out.calls[out.used++] = {1, client, list == &out.list, id};
	return out.count;
}
int MS View(LocalClientNum_t client, UIContextIndex_t, itemDef_s *target)
{
	out.calls[out.used++] = {2, client, target == &item, 0};
	return out.view;
}
void MS Maps(UIContextIndex_t i, listBoxDef_s *list)
{
	out.calls[out.used++] = {3, i, list == &out.list, 0};
	list->cursorPos[i] = 7;
}
int MS Atoi(const char *v) { return std::atoi(v); }
}

int UI_FeederCount(LocalClientNum_t c, UIContextIndex_t i, float id, listBoxDef_s *list) { return Count(c, i, id, list); }
int Item_ListBox_Viewmax(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *t) { return View(c, i, t); }
void UI_OverrideCursorPos_Maps(UIContextIndex_t i, listBoxDef_s *list) { Maps(i, list); }
extern "C" void *CursorHook(int i)
{
	void *hooks[] = {(void *)Count, (void *)View, (void *)Maps, (void *)Atoi};
	return hooks[i];
}
extern "C" int CheckCursor(unsigned char *image, unsigned *rva, unsigned target, unsigned op, unsigned seed)
{
	auto &original = *reinterpret_cast<sharedUiInfo_t *>(image + rva[0]);
	auto *fn = image + target;
	unsigned rng = seed;
	auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
	current.type = DVAR_TYPE_INT;
	current.current.integer = next(80) - 8;
	switch (next(5))
	{
	case 0: current.type = DVAR_TYPE_STRING; current.current.string = "3"; break;
	case 1: current.type = DVAR_TYPE_BOOL; current.current.enabled = next(2); break;
	case 2: current.type = DVAR_TYPE_FLOAT; current.current.value = (next(135) - 8) / 4.f; break;
	}
	ui_currentNetMap = store_uiGameTypeIndex = next(10) ? &current : nullptr;
	*reinterpret_cast<const dvar_t **>(image + rva[1]) = ui_currentNetMap;
	*reinterpret_cast<const dvar_t **>(image + rva[2]) = store_uiGameTypeIndex;
	*reinterpret_cast<int *>(image + rva[3]) = numGametypes = next(8);
	original.mapCount = sharedUiInfo.mapCount = next(48);
	for (int i = 0; i < 48; ++i)
	{
		auto &map = sharedUiInfo.mapList[i];
		map.active = next(3);
		map.gameTypeMask = rng ^ (rng << 12);
		original.mapList[i] = map;
	}
	if (!op)
	{
		int result = ((int (MS *)())fn)();
		if (result != UI_MapCountByGameType()) return 1;
		if (std::memcmp(original.mapList, sharedUiInfo.mapList, 48 * sizeof(mapInfo))) return 2;
		return 0;
	}

	item.dataType = ITEM_TYPE_LISTBOX;
	item.typeData.textDef = &text;
	text.textTypeData.focusItemDef = &focus;
	focus.focusTypeData.listBox = &out.list;
	auto &status = sharedUiInfo.serverStatus;
	original.serverStatus.currentServer = status.currentServer = next(24) - 2;
	original.serverStatus.numDisplayServers = status.numDisplayServers = next(26);
	static char blank[] = "", filled[] = "cell";
	for (int i = 0; i < 16; ++i)
	{
		rows[i].cells = cells[i];
		for (auto &cell : cells[i])
			cell.stringValue = next(2) ? nullptr : next(4) ? blank : filled;
	}
	static const int feeders[] = {1, 2, 2, 2, 2, 4, 4, 27, 54, 54, 48, 51, 55, 56, 59, 63, 68, 79, -1};
	out = {};
	out.count = next(24);
	out.view = next(12);
	out.list.special = feeders[seed % 19] + next(2) * 0.5f;
	out.list.cursorPos[0] = next(22) - 3;
	out.list.startPos[0] = next(12);
	out.list.endPos[0] = next(24);
	out.list.numColumns = next(17);
	out.list.rowCount = next(17);
	out.list.rows = rows;
	auto client = next(2) ? LOCAL_CLIENT_0 : (LocalClientNum_t)-1;
	State initial = out;
	((void (MS *)(LocalClientNum_t, UIContextIndex_t, itemDef_s *))fn)(client, UI_CONTEXT_0, &item);
	expected = out;
	out = initial;
	UI_OverrideCursorPos(client, UI_CONTEXT_0, &item);
	if (original.serverStatus.currentServer != status.currentServer) return 3;
	if (std::memcmp(&expected.list, &out.list, sizeof(out.list))) return 4;
	return std::memcmp(&expected, &out, sizeof(out)) ? 5 : 0;
}
