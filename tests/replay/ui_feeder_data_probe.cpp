#include "universal/q_shared.h"
#include "ui/ui_shared.h"
#include <cstdlib>
#include <cstring>
#define MS __attribute__((ms_abi))

#ifndef T6_STORE_SP
bool UI_FeederDataExtended(LocalClientNum_t, itemDef_s *, const char *, const char **, float *);
bool UI_Project_FeederDataExtended(ControllerIndex_t, UIContextIndex_t, int, listBoxDef_s *, const char *, const char **, float *);
#endif
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];

namespace
{
struct Result
{
	const char *text;
	float number;
	int ok, countCalls, client;
	float feeder;
	bool matched;
};
Result out, expected;
listBoxDef_s list;
void *compare;
int count;

int MS Count(LocalClientNum_t client, UIContextIndex_t, float id, listBoxDef_s *target)
{
	++out.countCalls;
	out.client = client;
	out.feeder = id;
	out.matched = target == &list;
	return count;
}
int MS Atoi(const char *key) { return std::atoi(key); }
}
extern "C" void *DataHook(int i) { return i ? (void *)Atoi : (void *)Count; }
int UI_FeederCount(LocalClientNum_t c, UIContextIndex_t i, float id, listBoxDef_s *target) { return Count(c, i, id, target); }
int I_stricmp(const char *a, const char *b) { return ((int (MS *)(const char *, const char *))compare)(a, b); }

extern "C" int CheckData(void *fn, ClientGameState *originalStates, void *stricmp, unsigned op, unsigned seed)
{
	static const char *keys[] = {"count", "COUNT", "Selection", "selection", "Action", "ACTION", "0", "1",
	                             "2", "3", "  +4", "5suffix", "6", "7", "8", "", "name", "Xuid", "NoMatch"};
	static const float feeders[] = {54, 54.75f, 54, 54, 3, 51, 55, 56, 63, 1, 4, 0, -1, 54, 62, 57};
	const char *key = keys[seed % 19];
	const float feeder = feeders[seed / 19 % 16];
	compare = stricmp;
	count = int(seed * 9973u);
	const auto client = LOCAL_CLIENT_0;
	clientGameStates[0].localClientNum = seed % 3 ? client : INVALID_LOCAL_CLIENT;
	clientGameStates[0].uiContextIndex = UI_CONTEXT_0;
	originalStates[0] = clientGameStates[0];
	// The backing arrays cover the full range of probes, even when the declared row/column count is smaller.
	MenuRow rows[5] = {};
	MenuCell cells[5][8] = {};
	char strings[5][9][2] = {};
	for (int i = 0; i < 5; ++i)
	{
		rows[i].cells = cells[i];
		rows[i].eventName = strings[i][8];
		for (int j = 0; j < 8; ++j)
			cells[i][j].stringValue = seed % 11 ? strings[i][j] : nullptr;
	}
	list.special = feeder;
	list.rows = rows;
	list.numColumns = seed % 9;
	list.rowCount = seed % 6;
	list.cursorPos[0] = (seed / 5) % 5;
	list.mousePos = (seed / 7) % 5;
	itemDef_s item{};
	textDef_s text{};
	focusItemDef_s focus{};
	item.dataType = seed % 37 ? ITEM_TYPE_LISTBOX : 0;
	item.typeData.textDef = &text;
	text.textTypeData.focusItemDef = &focus;
	focus.focusTypeData.listBox = seed % 31 ? &list : nullptr;
	for (int pass = 0; pass < 2; ++pass)
	{
		out = {key, -137.5f, 0, 0, -1, -1, false};
		if (op < 2)
		{
			if (!pass)
				out.ok = ((bool (MS *)(LocalClientNum_t, itemDef_s *, const char *, const char **, float *))fn)
				         (client, &item, key, &out.text, &out.number);
#ifndef T6_STORE_SP
			else if (op == 1) out.ok = UI_FeederDataExtended(client, &item, key, &out.text, &out.number);
#endif
			else out.ok = UI_FeederData(client, &item, key, &out.text, &out.number);
		}
#ifndef T6_STORE_SP
		else
		{
			auto controller = ControllerIndex_t(0);
			if (!pass)
				out.ok = ((bool (MS *)(ControllerIndex_t, UIContextIndex_t, int, listBoxDef_s *, const char *, const char **, float *))fn)
				         (controller, UI_CONTEXT_0, (int)feeder, &list, key, &out.text, &out.number);
			else out.ok = UI_Project_FeederDataExtended(controller, UI_CONTEXT_0, (int)feeder, &list, key, &out.text, &out.number);
		}
#endif
		if (!pass) expected = out;
	}
	if (out.ok != expected.ok) return 1;
	if (out.text != expected.text || out.number != expected.number) return 2;
	if (out.client != expected.client || out.countCalls != expected.countCalls ||
	    out.feeder != expected.feeder || out.matched != expected.matched) return 3;
	return 0;
}
