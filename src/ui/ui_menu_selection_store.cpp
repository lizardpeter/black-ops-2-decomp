// ui/ui_shared.cpp: menu stack queries and feeder selection.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include "ui/ui_shared.h"

static_assert(offsetof(menuDef_t, control) == 0x16C && offsetof(menuClientNum_t, localClientNum) == 8,
              "Store menu client selection");

// 00727410  ui/ui_shared.cpp:10605 (Campaign 1403C1A80, inlined in MP and ZM)
menuDef_t *Menu_GetFocused(UiContext *dc)
{
	for (int i = dc->openMenuCount - 1; i >= 0; --i)
	{
		menuDef_t *menu = dc->menuStack[i].menu;
		const int flags = menu->window.dynamicFlags[dc->contextIndex];
		if ((flags & WINDOW_VISIBLE) && (flags & WINDOW_HAS_FOCUS))
			return menu;
	}
	return nullptr;
}

// 14042DF40. The third parameter from the Xbox 360 signature is overwritten before it is read.
void Menu_SetFeederSelection(LocalClientNum_t client, UiContext *dc, menuDef_t *menu, int feeder, int index,
                             const char *menuName)
{
	menu = menuName ? Menus_FindByName(dc, menuName) : Menu_GetFocused(dc);
	if (!menu)
		return;
	for (int i = 0; i < menu->itemCount; ++i)
	{
		itemDef_s *item = menu->items[i];
		if (item->type != ITEM_TYPE_LISTBOX)
			continue;
		// B1322: assumes a list box always has valid list data. UCOMISS/JNE also accepts a NaN feeder.
		listBoxDef_s *list = Item_GetListBoxDef(item);
		if ((float)feeder < list->special || (float)feeder > list->special)
			continue;
		const int view = Item_ListBox_Viewmax(client, dc->contextIndex, item);
		int &start = list->startPos[dc->contextIndex];
		if (index < start)
			start = index;
		// B1323: the first index beyond the visible rows does not move the start.
		else if ((int)((unsigned)index - (unsigned)start) > view)
			start = (int)((unsigned)index - (unsigned)view + 1);
		const int count = UI_FeederCount(client, dc->contextIndex, list->special, list);
		Item_ListBox_SetCursorPos(client, dc->contextIndex, item, count - 1, view, index);
	}
}

// 14042F8D0 (descriptive name). Menu_PaintAll uses the stack entry's client when the menu or a parent
// has control 3. Look up the topmost occurrence of the menu, but read the client from the requested entry.
LocalClientNum_t Menu_PaintClientNum(LocalClientNum_t localClientNum, UiContext *dc, int menuIndex)
{
	const menuClientNum_t &entry = dc->menuStack[menuIndex];
	if (entry.menu)
	{
		int i = dc->openMenuCount - 1;
		while (i >= 0 && dc->menuStack[i].menu != entry.menu)
			--i;
		for (; i >= 0; --i)
			if (dc->menuStack[i].menu->control == 3)
				return entry.localClientNum;
	}
	return localClientNum;
}
#endif
