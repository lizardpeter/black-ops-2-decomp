#include "universal/q_shared.h"
#include "ui/ui_shared.h"
#include <cstring>

#define MS __attribute__((ms_abi))
itemDef_s *Menu_ClearFocus(LocalClientNum_t, UiContext *, menuDef_t *);
void Menu_LoseFocusDueToOpen(LocalClientNum_t, UiContext *, menuDef_t *);
int Item_ListBox_MaxScroll(LocalClientNum_t, UIContextIndex_t, itemDef_s *);
float Item_ListBox_ThumbPosition(LocalClientNum_t, UIContextIndex_t, itemDef_s *);
void Item_ListBox_Page(LocalClientNum_t, UIContextIndex_t, itemDef_s *, int, int, int, int);

namespace
{
struct State
{
	UiContext dc;
	menuDef_t menu;
	itemDef_s items[16];
	itemDef_s *pointers[16];
	textDef_s text;
	focusItemDef_s focus;
	listBoxDef_s list;
	int count, visible, used, max;
	float position;
	itemDef_s *previous;
	struct Call
	{
		int op, client, index, slot, before, value, extra;
		float feeder;
	} calls[16];
};
State s, expected;

void MS Event(LocalClientNum_t client, UiContext *dc, itemDef_s *item, const char *name)
{
	s.calls[s.used++] = {!std::strcmp(name, "leaveFocus") ? 1 : -1, client, dc->contextIndex,
	                     (int)(item - s.items), item->window.dynamicFlags[0], s.menu.window.dynamicFlags[0], 0, 0};
}
void MS Leave(LocalClientNum_t client, UiContext *dc, menuDef_t *menu)
{
	s.calls[s.used++] = {2, client, dc->contextIndex, 0, menu->window.dynamicFlags[0], 0, 0, 0};
}
// UI_FeederCount 1403F3400 overwrites EDX in the switch dispatch without reading the context.
int MS Count(LocalClientNum_t client, UIContextIndex_t, float feeder, listBoxDef_s *list)
{
	s.calls[s.used++] = {3, client, 0, list == &s.list, 0, 0, 0, feeder};
	return s.count;
}
int MS View(LocalClientNum_t client, UIContextIndex_t, itemDef_s *item)
{
	// The second register is dead after UI_FeederCount in the original. Viewmax ignores it.
	s.calls[s.used++] = {4, client, 0, (int)(item - s.items), 0, 0, 0, 0};
	return s.visible;
}
void MS Set(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item, int max, int view, int cursor)
{
	s.calls[s.used++] = {5, client, index, (int)(item - s.items), s.list.startPos[0], max, view, (float)cursor};
	s.list.cursorPos[0] = cursor;
}
}

void Item_RunEventScript(LocalClientNum_t client, UiContext *dc, itemDef_s *item, const char *name)
{
	Event(client, dc, item, name);
}
void Menu_RunLeaveFocusScript(LocalClientNum_t client, UiContext *dc, menuDef_t *menu) { Leave(client, dc, menu); }
int UI_FeederCount(LocalClientNum_t client, UIContextIndex_t index, float feeder, listBoxDef_s *list)
{
	return Count(client, index, feeder, list);
}
int Item_ListBox_Viewmax(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item)
{
	return View(client, index, item);
}
void Item_ListBox_SetCursorPos(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item, int max, int view, int cursor)
{
	Set(client, index, item, max, view, cursor);
}

extern "C" void *ControlHook(int i)
{
	void *hooks[] = {(void *)Event, (void *)Leave, (void *)Count, (void *)View, (void *)Set};
	return hooks[i];
}

extern "C" int CheckControl(void *original, unsigned op, unsigned seed)
{
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		auto client = next(2) ? LOCAL_CLIENT_0 : (LocalClientNum_t)-1;
		auto index = UIContextIndex_t(0);
		auto *menu = op == 0 && seed % 23 == 0 ? nullptr : &s.menu;
		s.menu.items = s.pointers;
		s.menu.itemCount = next(17);
		s.menu.window.dynamicFlags[0] = next(2) ? 6 : next(16);
		for (int i = 0; i < 16; ++i)
		{
			s.pointers[i] = &s.items[i];
			s.items[i].window.dynamicFlags[0] = next(2) ? 6 : next(16);
			s.items[i].dataType = next(32);
		}
		auto *item = s.items;
		if (op >= 2)
		{
			item->dataType = op == 3 && !next(8) ? 5 : ITEM_TYPE_LISTBOX;
			item->typeData.textDef = &s.text;
			s.text.textTypeData.focusItemDef = &s.focus;
			s.focus.focusTypeData.listBox = op == 3 && !next(8) ? nullptr : &s.list;
			item->window.staticFlags = next(2) ? WINDOW_HORIZONTAL : 0;
			item->window.rect = {(next(500) - 250) / 7.f, (next(500) - 250) / 11.f, next(700) / 3.f, next(500) / 3.f, 0, 0};
			s.list.special = next(400) / 3.f;
			s.list.startPos[0] = next(40);
			s.list.cursorPos[0] = next(40);
			s.list.notselectable = next(2);
			s.count = next(40);
			s.visible = next(26);
		}
		const int max = s.count - 1, scroll = s.count - s.visible, delta = next(130) - 65;
		switch (op)
		{
		case 0:
			s.previous = pass ? Menu_ClearFocus(client, &s.dc, menu)
			                  : ((itemDef_s *(MS *)(LocalClientNum_t, UiContext *, menuDef_t *))original)(client, &s.dc, menu);
			break;
		case 1:
			if (pass) Menu_LoseFocusDueToOpen(client, &s.dc, menu);
			else ((void (MS *)(LocalClientNum_t, UiContext *, menuDef_t *))original)(client, &s.dc, menu);
			break;
		case 2:
			s.max = pass ? Item_ListBox_MaxScroll(client, index, item)
			             : ((int (MS *)(LocalClientNum_t, UIContextIndex_t, itemDef_s *))original)(client, index, item);
			break;
		case 3:
			s.position = pass ? Item_ListBox_ThumbPosition(client, index, item)
			                  : ((float (MS *)(LocalClientNum_t, UIContextIndex_t, itemDef_s *))original)(client, index, item);
			break;
		case 4:
			if (pass) Item_ListBox_Page(client, index, item, max, scroll, s.visible, delta);
			else ((void (MS *)(LocalClientNum_t, UIContextIndex_t, itemDef_s *, int, int, int, int))original)(
				client, index, item, max, scroll, s.visible, delta);
			break;
		}
		if (!pass)
			std::memcpy(&expected, &s, sizeof(s));
	}
	return std::memcmp(&s, &expected, sizeof(s));
}
