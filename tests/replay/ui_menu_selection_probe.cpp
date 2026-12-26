#include "universal/q_shared.h"
#include "ui/ui_shared.h"
#include <cstdlib>
#include <cstring>
#include <limits>

#define MS __attribute__((ms_abi))
void Menu_SetFeederSelection(LocalClientNum_t, UiContext *, menuDef_t *, int, int, const char *);
LocalClientNum_t Menu_PaintClientNum(LocalClientNum_t, UiContext *, int);

namespace
{
struct State
{
	UiContext dc;
	menuDef_t menus[8];
	itemDef_s items[8];
	itemDef_s *slots[8];
	textDef_s texts[8];
	focusItemDef_s focuses[8];
	listBoxDef_s lists[8];
	menuDef_t *found, *result;
	int paintClient, view, count, used;
	struct Call
	{
		int op, slot, client, start, max, view, index;
	} calls[32];
};
State s, expected;
menuDef_t *MS Find(const UiContext *dc, const char *name)
{
	s.calls[s.used++] = {1, dc == &s.dc, !std::strcmp(name, "menu"), 0, 0, 0, 0};
	return s.found;
}
int MS View(LocalClientNum_t client, UIContextIndex_t, itemDef_s *item)
{
	// Viewmax ignores its second argument and callers leave EDX uninitialized.
	s.calls[s.used++] = {2, int(item - s.items), client, 0, 0, 0, 0};
	return s.view;
}
int MS Count(LocalClientNum_t client, UIContextIndex_t contextIndex, float id, listBoxDef_s *list)
{
	if (contextIndex != UI_CONTEXT_0 || std::memcmp(&id, &list->special, sizeof(float)))
		std::abort();
	s.calls[s.used++] = {3, int(list - s.lists), client, list->startPos[0], 0, 0, 0};
	return s.count;
}
void MS Set(LocalClientNum_t client, UIContextIndex_t contextIndex, itemDef_s *item, int max, int view, int index)
{
	int slot = int(item - s.items);
	s.calls[s.used++] = {4, slot, client, s.lists[slot].startPos[contextIndex], max, view, index};
	s.lists[slot].cursorPos[contextIndex] = index;
}
}
menuDef_t *Menus_FindByName(const UiContext *dc, const char *name) { return Find(dc, name); }
int Item_ListBox_Viewmax(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item) { return View(c, i, item); }
int UI_FeederCount(LocalClientNum_t c, UIContextIndex_t i, float f, listBoxDef_s *list) { return Count(c, i, f, list); }
void Item_ListBox_SetCursorPos(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item, int max, int view, int index)
{
	Set(c, i, item, max, view, index);
}
extern "C" void *SelectionHook(int i)
{
	void *hooks[] = {(void *)Find, (void *)View, (void *)Count, (void *)Set};
	return hooks[i];
}
extern "C" int CheckSelection(void *original, unsigned op, unsigned seed)
{
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		auto client = next(2) ? LOCAL_CLIENT_0 : (LocalClientNum_t)-1;
		auto *dc = &s.dc;
		dc->openMenuCount = next(17);
		const int menuIndex = next(16);
		const int feeder = next(30);
		const char *name = next(2) ? "menu" : nullptr;
		const int index = next(45) - 5;
		s.count = next(45);
		s.view = next(12);
		s.found = next(4) ? &s.menus[next(8)] : nullptr;
		for (int i = 0; i < 16; ++i)
		{
			auto &slot = dc->menuStack[i];
			slot.menu = i < dc->openMenuCount || next(2) ? &s.menus[next(8)] : nullptr;
			slot.localClientNum = (LocalClientNum_t)next(4);
		}
		for (int i = 0; i < 8; ++i)
		{
			s.menus[i].window.dynamicFlags[0] = next(8);
			s.menus[i].control = next(5);
			s.menus[i].itemCount = next(9);
			s.menus[i].items = s.slots;
			s.slots[i] = &s.items[i];
			s.items[i].type = s.items[i].dataType = next(3) ? ITEM_TYPE_LISTBOX : 5;
			s.items[i].typeData.textDef = &s.texts[i];
			s.texts[i].textTypeData.focusItemDef = &s.focuses[i];
			s.focuses[i].focusTypeData.listBox = &s.lists[i];
			s.lists[i].special = next(2) ? (float)feeder : next(120) / 3.f;
			if (!next(23)) s.lists[i].special = std::numeric_limits<float>::quiet_NaN();
			s.lists[i].startPos[0] = next(5) ? next(25) : index - s.view;
		}
		if (op == 0)
		{
			if (pass) Menu_SetFeederSelection(client, dc, s.menus, feeder, index, name);
			else ((void (MS *)(LocalClientNum_t, UiContext *, menuDef_t *, int, int, const char *))original)(
			    client, dc, s.menus, feeder, index, name);
		}
		else if (op == 1)
			s.paintClient = pass ? Menu_PaintClientNum(client, dc, menuIndex)
			                     : ((LocalClientNum_t (MS *)(LocalClientNum_t, UiContext *, int))original)(client, dc, menuIndex);
		else
			s.result = pass ? Menu_GetFocused(dc) : ((menuDef_t *(MS *)(UiContext *))original)(dc);
		if (!pass)
			std::memcpy(&expected, &s, sizeof(s));
	}
	return std::memcmp(&s, &expected, sizeof(s));
}
