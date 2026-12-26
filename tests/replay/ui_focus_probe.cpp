#include "universal/q_shared.h"
#include "ui/ui_main_store.h"
#include <cstdlib>
#include <limits>
#include <cstring>

#define MS __attribute__((ms_abi))
extern "C" { uiInfo_s store_uiRefresh_info; }
itemDef_s *itemCapture;
int g_waitingForKey;
rectDef_s rect;

void Item_MouseEnter(LocalClientNum_t, UiContext *, itemDef_s *, float, float);
rectDef_s *Item_CorrectedTextRect(UIContextIndex_t, itemDef_s *);

namespace
{
struct State
{
	UiContext dc;
	menuDef_t menu, cover;
	itemDef_s items[8];
	itemDef_s *slots[8];
	textDef_s texts[8];
	focusItemDef_s focuses[8];
	listBoxDef_s lists[8];
	UIAnimInfo anim;
	int visible[8], enabled[8], shown[8], open, found, overrideRow;
	rectDef_s corrected;
	int result, used;
	struct Call
	{
		int op, slot, flags, client, value;
		float x, y;
		rectDef_s bounds;
	} calls[192];
};
State s, expected;

void Trace(int op, const itemDef_s *item, int client, int value, float x = 0, float y = 0)
{
	if (s.used >= 192)
		std::abort();
	s.calls[s.used++] = {op, item ? int(item - s.items) : -1, item ? item->window.dynamicFlags[0] : 0,
	                     client, value, x, y, {}};
}
int MS Visible(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item)
{
	Trace(1, item, client, index);
	return s.visible[item - s.items];
}
int MS Enabled(const itemDef_s *item, int flag)
{
	Trace(2, item, 0, flag);
	return (flag == 1 ? s.enabled : s.shown)[item - s.items];
}
int MS Hit(UIContextIndex_t index, const rectDef_s *bounds, float x, float y)
{
	Trace(3, nullptr, 0, index, x, y);
	s.calls[s.used - 1].bounds = *bounds;
	return x >= bounds->x && x <= bounds->x + bounds->w && y >= bounds->y && y <= bounds->y + bounds->h;
}
void MS Event(LocalClientNum_t client, UiContext *, itemDef_s *item, const char *name)
{
	int event = !std::strcmp(name, "onFocus") ? 1 : !std::strcmp(name, "leaveFocus") ? 2 :
	            !std::strcmp(name, "onListboxSelectionChange") ? 3 : -1;
	Trace(4, item, client, event);
}
void MS Script(LocalClientNum_t client, UiContext *, itemDef_s *item, const char *script)
{
	Trace(5, item, client, script ? script[0] : -1);
}
void MS Override(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item)
{
	Trace(6, item, client, index);
	if (auto *list = Item_GetListBoxDef(item))
		list->cursorPos[index] = s.overrideRow;
}
void MS Selection(LocalClientNum_t client, UIContextIndex_t, float feeder, int row)
{
	// UI_FeederSelection dispatches on the feeder and does not use the context register.
#ifdef T6_STORE_SP
	// Campaign also overwrites ECX in its jump table before any read of the client.
	client = LOCAL_CLIENT_0;
#endif
	Trace(7, nullptr, client, row, feeder);
}
void MS Enter(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item, float x, float y)
{
	Trace(8, item, client, index, x, y);
}
menuDef_t *MS Find(const UiContext *, const char *name)
{
	Trace(9, nullptr, 0, name == s.menu.window.name);
	return s.found ? &s.menu : nullptr;
}
bool MS Open(LocalClientNum_t client, UiContext *, menuDef_t *menu)
{
	Trace(10, nullptr, client, menu == &s.menu);
	return s.open != 0;
}
}

int Item_IsVisible(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item) { return Visible(c, i, item); }
int Item_EnableShowViaDvar(const itemDef_s *item, int flag) { return Enabled(item, flag); }
int Rect_ContainsPoint(UIContextIndex_t i, const rectDef_s *r, float x, float y) { return Hit(i, r, x, y); }
void Item_RunEventScript(LocalClientNum_t c, UiContext *dc, itemDef_s *item, const char *n) { Event(c, dc, item, n); }
void Item_RunScript(LocalClientNum_t c, UiContext *dc, itemDef_s *item, const char *n) { Script(c, dc, item, n); }
void UI_OverrideCursorPos(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item) { Override(c, i, item); }
void UI_FeederSelection(LocalClientNum_t c, UIContextIndex_t i, float f, int row) { Selection(c, i, f, row); }
void Item_ListBox_MouseEnter(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item, float x, float y)
{
	Enter(c, i, item, x, y);
}
menuDef_t *Menus_FindByName(const UiContext *dc, const char *name) { return Find(dc, name); }
bool Menu_IsVisible(LocalClientNum_t c, UiContext *dc, menuDef_t *menu) { return Open(c, dc, menu); }

extern "C" void *FocusHook(int i)
{
	void *hooks[] = {(void *)Visible, (void *)Enabled, (void *)Hit, (void *)Event, (void *)Script,
	                 (void *)Override, (void *)Selection, (void *)Enter, (void *)Find, (void *)Open};
	return hooks[i];
}

extern "C" int CheckFocus(unsigned char *image, unsigned *layout, unsigned rva, unsigned op, unsigned seed)
{
	static const int types[] = {1, 3, 4, 4, 4, 8, 10, 11, 19, 20, 21, 22, 30, 0};
	void *original = image + rva;
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		auto client = next(5) ? LOCAL_CLIENT_0 : INVALID_LOCAL_CLIENT;
		auto *dc = &s.dc;
		auto *menu = &s.menu;
		dc->isCursorVisible = next(6);
		dc->cursor = {next(75) / 2.f, next(75) / 2.f};
		dc->menuStack[0].menu = menu;
		dc->menuStack[1].menu = &s.cover;
		dc->openMenuCount = next(3);
		s.cover.window.dynamicFlags[0] = next(2) ? 6 : 0;
		s.cover.window.rect = {5, 5, 20, 20, 0, 0};
		menu->ui3dWindowId = next(8) ? -1 : 1;
		menu->window.dynamicFlags[0] = next(3) ? 4 | next(4) : 0x4000;
		menu->window.rect = {0, 0, 40, 40, 0, 0};
		menu->window.name = next(5) ? "settings" : nullptr;
		menu->itemCount = next(9);
		menu->items = s.slots;
		menu->cursorItem[0] = -1;
		s.found = next(4);
		s.open = next(3);
		s.overrideRow = next(8) - 1;
		s.anim.animating = next(2);
		for (int i = 0; i < 8; ++i)
		{
			auto &item = s.items[i];
			s.slots[i] = &item;
			item.parent = menu;
			item.type = item.dataType = types[next(14)];
			item.window.staticFlags = !next(10) ? WINDOW_DECORATION : 0;
			item.window.dynamicFlags[0] = next(3) ? 4 | next(4) | (next(2) << 6) : next(0x8000);
			item.window.modal = !next(6);
			item.window.rect = {next(30) / 2.f, next(30) / 2.f, 25, 25, next(11), next(11)};
			item.animInfo = next(2) ? nullptr : &s.anim;
			item.dvarFlags = next(16);
			s.visible[i] = next(5);
			s.enabled[i] = next(5);
			s.shown[i] = next(5);
			item.typeData.textDef = &s.texts[i];
			s.texts[i].text = next(2) ? "button" : nullptr;
			s.texts[i].textRect[0] = {next(20) / 2.f, 25, next(4) ? 24.f : 0.f, 18, next(11), next(11)};
			if (op == 3 && seed % 17 == 0)
				s.texts[i].textRect[0].w = std::numeric_limits<float>::quiet_NaN();
			s.texts[i].textTypeData.focusItemDef = &s.focuses[i];
			if (item.type == ITEM_TYPE_BLANK_BUTTON)
				item.typeData.blankButtonDef = &s.focuses[i];
			auto &focus = s.focuses[i];
			focus.mouseEnterText = next(2) ? "a" : nullptr;
			focus.mouseExitText = next(2) ? "b" : nullptr;
			focus.mouseEnter = next(2) ? "c" : nullptr;
			focus.mouseExit = next(2) ? "d" : nullptr;
			focus.focusTypeData.listBox = next(6) ? &s.lists[i] : nullptr;
			s.lists[i].special = next(80) / 3.f;
		}
		itemCapture = next(10) ? nullptr : s.items;
		g_waitingForKey = !next(10);
		std::memcpy(image + layout[0], &itemCapture, sizeof(itemCapture));
		std::memcpy(image + layout[1], &g_waitingForKey, sizeof(g_waitingForKey));
		store_uiRefresh_info.uiDC = s.dc;
		std::memcpy(image + layout[2], &s.dc, sizeof(s.dc));
		auto *item = s.items + next(8);
		float x = dc->cursor.x, y = dc->cursor.y;
		switch (op)
		{
		case 0:
			if (!next(32)) item = nullptr;
			s.result = pass ? Item_SetFocus(client, dc, item, x, y)
			                : ((int (MS *)(LocalClientNum_t, UiContext *, itemDef_s *, float, float))original)(
			                      client, dc, item, x, y);
			break;
		case 1:
			if (pass) Item_MouseEnter(client, dc, item, x, y);
			else ((void (MS *)(LocalClientNum_t, UiContext *, itemDef_s *, float, float))original)(client, dc, item, x, y);
			break;
		case 2:
			if (!next(32)) menu = nullptr;
			s.result = pass ? Menu_HandleMouseMove(client, dc, menu)
			                : ((int (MS *)(LocalClientNum_t, UiContext *, menuDef_t *))original)(client, dc, menu);
			break;
		case 3:
			s.corrected = pass ? *Item_CorrectedTextRect(UI_CONTEXT_0, item)
			                   : *((rectDef_s *(MS *)(UIContextIndex_t, itemDef_s *))original)(UI_CONTEXT_0, item);
			break;
		}
		if (!pass)
			std::memcpy(&expected, &s, sizeof(s));
	}
	return std::memcmp(&s, &expected, sizeof(s));
}
