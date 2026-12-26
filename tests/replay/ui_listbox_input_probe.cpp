// Preserve the call order, cursor and item state, click deadline and auto-repeat timers.
#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "ui/ui_shared.h"
#include <cstring>
#include <strings.h>
#define MS __attribute__((ms_abi))
int lastListBoxClickTime;
const dvar_t *ui_listboxIndex;
extern "C" { uiInfo_s store_uiRefresh_info; }

void Item_ListBox_Scroll(LocalClientNum_t, UIContextIndex_t, itemDef_s *, int, int, int, int);
int Item_ListBox_HandleKey(LocalClientNum_t, UiContext *, itemDef_s *, int, int, int);
void Scroll_ListBox_AutoFunc(LocalClientNum_t, UiContext *, void *);
void Scroll_ListBox_ThumbFunc(LocalClientNum_t, UiContext *, void *);

namespace
{
struct State
{
	int result, click, used;
	struct Call { int op, client, key, value, start, cursor; } calls[32];
	itemDef_s item;
	textDef_s text;
	focusItemDef_s focus;
	listBoxDef_s list;
	scrollInfo_s scroll;
};
State s, expected;
UiContext dc;
menuDef_t menu;
GenericEventHandler events[2];
GenericEventScript script;
ItemKeyHandler keys[2];
MenuRow rows[48];
int count, view, inside, overrideKey, visible;

void Log(int kind, int client, int key, int value)
{
	s.calls[s.used++] = {kind, client, key, value, s.list.startPos[0], s.list.cursorPos[0]};
}
int MS Contains(UIContextIndex_t index, const rectDef_s *rect, float x, float y)
{
	Log(1, index, rect == &s.item.window.rect, x == dc.cursor.x && y == dc.cursor.y);
	return inside;
}
int MS Count(LocalClientNum_t client, UIContextIndex_t, float id, listBoxDef_s *list)
{
	Log(2, client, (int)id, list == &s.list);
	return count;
}
void MS Override(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item)
{
	Log(3, client, index, item == &s.item);
}
int MS View(LocalClientNum_t client, UIContextIndex_t, itemDef_s *item)
{
	Log(4, client, 0, item == &s.item);
	return view;
}
bool MS Key(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item, int key)
{
	Log(5, client, key, item == &s.item);
	return overrideKey;
}
void MS Selection(LocalClientNum_t client, UIContextIndex_t, float id, int pos)
{
#ifdef T6_STORE_SP
	// The campaign dispatcher 140391700 takes only the feeder and the selection.
	client = LOCAL_CLIENT_0;
#endif
	Log(6, client, (int)id, pos);
}
void MS Single(LocalClientNum_t client, UiContext *context, itemDef_s *item, GenericEventScript *event)
{
	Log(7, client, event == &script, item == &s.item && context == &dc);
}
void MS Event(LocalClientNum_t client, UiContext *context, itemDef_s *item, const char *name)
{
	const char *names[] = {"doubleClick", "RightClick", "row", "onListboxSelectionChange"};
	int i = 0;
	while (i < 4 && std::strcmp(names[i], name)) ++i;
	Log(8, client, i, item == &s.item && (context == &dc) == (i < 2));
}
void MS Set(const dvar_t *, int value, DvarSetSource source) { Log(9, source, value, 0); }
bool MS Open(LocalClientNum_t client, const char *name)
{
	Log(10, client, !std::strcmp(name, "menu"), visible);
	return visible;
}
}

extern "C" void *InputHook(int i)
{
	void *hooks[] = {(void *)Contains, (void *)Count, (void *)Override, (void *)View, (void *)Key,
	                 (void *)Selection, (void *)Single, (void *)Event, (void *)Set, (void *)Open};
	return hooks[i];
}
int Rect_ContainsPoint(UIContextIndex_t i, const rectDef_s *r, float x, float y) { return Contains(i, r, x, y); }
int UI_FeederCount(LocalClientNum_t c, UIContextIndex_t i, float id, listBoxDef_s *list) { return Count(c, i, id, list); }
void UI_OverrideCursorPos(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item) { Override(c, i, item); }
int Item_ListBox_Viewmax(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item) { return View(c, i, item); }
bool UI_OverrideKeyPress(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item, int key) { return Key(c, i, item, key); }
void UI_FeederSelection(LocalClientNum_t c, UIContextIndex_t i, float id, int pos) { Selection(c, i, id, pos); }
void Item_RunSingleEventScript(LocalClientNum_t c, UiContext *d, itemDef_s *item, GenericEventScript *e) { Single(c, d, item, e); }
void Item_RunEventScript(LocalClientNum_t c, UiContext *d, itemDef_s *item, const char *name) { Event(c, d, item, name); }
void Dvar_SetInt(const dvar_t *d, int value) { Set(d, value, DVAR_SOURCE_INTERNAL); }
bool Menu_IsMenuOpenAndVisible(LocalClientNum_t client, const char *name) { return Open(client, name); }
int I_stricmp(const char *a, const char *b) { return strcasecmp(a, b); }

extern "C" int CheckInput(void *fn, int *click, unsigned op, unsigned seed)
{
	static const int inputs[] = {1, 13, 20, 21, 22, 23, 28, 29, 30, 31, 32, 154, 155, 156, 157,
	                             163, 164, 165, 166, 182, 183, 184, 185, 187, 188, 189, 190, 200, 201,
	                             205, 206, 200, 201, 200, 201, 200, 1, 123, 101, 4};
	const int key = inputs[seed % (sizeof(inputs) / sizeof(*inputs))];
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		auto client = next(2) ? LOCAL_CLIENT_0 : (LocalClientNum_t)-1;
		auto index = UI_CONTEXT_0;
		dc.contextIndex = index;
		dc.isCursorVisible = next(6) != 0;
		dc.realTime = next(2000) + 1000;
		dc.cursor = {(next(1800) - 180) / 10.f, (next(1900) - 170) / 10.f};
		*click = lastListBoxClickTime = dc.realTime + next(9) - 4;
		count = next(35);
		view = next(15);
		inside = next(4) != 0;
		overrideKey = next(8) == 0;
		visible = next(2);
		auto *item = &s.item;
		item->dataType = ITEM_TYPE_LISTBOX;
		item->typeData.textDef = &s.text;
		s.text.textTypeData.focusItemDef = &s.focus;
		s.focus.focusTypeData.listBox = op != 0 && !next(41) ? nullptr : &s.list;
		keys[0] = {4, nullptr, &keys[1]};
		keys[1] = {101, &script, nullptr};
		s.focus.onKey = keys;
		events[0] = {"open", nullptr, &events[1]};
		events[1] = {"DoubleCLICK", &script, nullptr};
		item->onEvent = next(3) ? events : nullptr;
		item->parent = &menu;
#ifndef T6_STORE_SP
		menu.window.name = next(2) ? "menu" : nullptr;
#endif
		item->window.modal = next(3) == 0;
		item->window.staticFlags = next(2) ? WINDOW_HORIZONTAL : 0;
		item->window.dynamicFlags[0] = (next(5) ? WINDOW_HAS_FOCUS : 0) | (next(3) ? 0 : (next(32) << 8));
		item->window.rect = {20, 15, (float)next(150), (float)next(150), 0, 0};
		s.list.special = next(4) ? 2.0f : 54.0f;
		s.list.rows = rows;
		static char event[] = "row", empty[] = "";
		for (int i = 0; i < 48; ++i) rows[i].onFocusEventName = (i & 1) ? event : empty;
		s.list.usePaging = next(2);
		s.list.notselectable = next(4) == 0;
		s.list.cursorPos[0] = next(30) - 1;
		s.list.mousePos = next(2) ? next(35) - 1 : s.list.cursorPos[0];
		s.list.startPos[0] = next(10);
		s.list.endPos[0] = s.list.startPos[0] + next(20);
		s.scroll = {dc.realTime + next(9) - 5, dc.realTime + next(7) - 3, next(7) * 40 + 20, key,
		            next(3) ? 0 : dc.cursor.x, next(3) ? 0 : dc.cursor.y, item, next(2)};
		if (op == 0)
		{
			int max = count ? count - 1 : 0, limit = count > view ? count - view : 0, delta = next(17) - 8;
			if (pass) Item_ListBox_Scroll(client, index, item, max, limit, view, delta);
			else ((void (MS *)(LocalClientNum_t, UIContextIndex_t, itemDef_s *, int, int, int, int))fn)
			    (client, index, item, max, limit, view, delta);
		}
		else if (op == 1)
		{
			const int down = next(2), force = next(2);
			if (pass) s.result = Item_ListBox_HandleKey(client, &dc, item, key, down, force);
			else s.result = ((int (MS *)(LocalClientNum_t, UiContext *, itemDef_s *, int, int, int))fn)
			                    (client, &dc, item, key, down, force);
		}
		else if (!pass) ((void (MS *)(LocalClientNum_t, UiContext *, void *))fn)(client, &dc, &s.scroll);
		else if (op == 2) Scroll_ListBox_AutoFunc(client, &dc, &s.scroll);
		else Scroll_ListBox_ThumbFunc(client, &dc, &s.scroll);
		s.click = pass ? lastListBoxClickTime : *click;
		if (!pass) expected = s;
	}
	const auto *want = reinterpret_cast<const unsigned char *>(&expected);
	const auto *got = reinterpret_cast<const unsigned char *>(&s);
	for (unsigned i = 0; i < sizeof(s); ++i)
		if (want[i] != got[i]) return i + 1;
	return 0;
}
