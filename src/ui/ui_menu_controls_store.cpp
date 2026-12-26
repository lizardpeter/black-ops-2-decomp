// ui/ui_shared.cpp, Store builds. Focus changes and list box movement.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include "ui/ui_shared.h"

void Menu_RunLeaveFocusScript(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu);
void Item_RunEventScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char *eventName);

static inline bool VisibleAndFocused(const windowDef_t &window, UIContextIndex_t contextIndex)
{
	const int mask = WINDOW_VISIBLE | WINDOW_HAS_FOCUS;
	return (window.dynamicFlags[contextIndex] & mask) == mask;
}

// 0072B950  ui/ui_shared.cpp:867 (1404180F0)
itemDef_s *Menu_ClearFocus(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu)
{
	if (!menu)
		return nullptr;

	itemDef_s *previous = nullptr;
	for (int i = 0; i < menu->itemCount; ++i)
	{
		itemDef_s *item = menu->items[i];
		if (!VisibleAndFocused(item->window, dc->contextIndex))
			continue;
		item->window.dynamicFlags[dc->contextIndex] &= ~WINDOW_HAS_FOCUS;
		previous = item;
		if (Item_IsFocusDefType(item))
		{
			Item_RunEventScript(localClientNum, dc, item, "leaveFocus");
			break;
		}
	}
	return previous;
}

// 0072BF00  ui/ui_shared.cpp:1665 (140419BD0)
void Menu_LoseFocusDueToOpen(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu)
{
	if (!VisibleAndFocused(menu->window, dc->contextIndex))
		return;
	Menu_RunLeaveFocusScript(localClientNum, dc, menu);
	menu->window.dynamicFlags[dc->contextIndex] &= ~WINDOW_HAS_FOCUS;
	// The item keeps its own focus bit for when the covering menu closes.
	for (int i = 0; i < menu->itemCount; ++i)
	{
		itemDef_s *item = menu->items[i];
		if (VisibleAndFocused(item->window, dc->contextIndex) && Item_IsFocusDefType(item))
		{
			Item_RunEventScript(localClientNum, dc, item, "leaveFocus");
			break;
		}
	}
}

static_assert(offsetof(listBoxDef_s, startPos) == 8 && offsetof(listBoxDef_s, special) == 0x20, "list box scroll");

// 00728410  ui/ui_shared.cpp:5017 (140421280)
int Item_ListBox_MaxScroll(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	const int count = UI_FeederCount(localClientNum, contextIndex, list->special, list);
	const int max = count - Item_ListBox_Viewmax(localClientNum, contextIndex, item);
	return max > 0 ? max : 0;
}

// 00728460  ui/ui_shared.cpp:5088 (1404214C0)
float Item_ListBox_ThumbPosition(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	if (!list)
		return 0.0f;

	const int max = Item_ListBox_MaxScroll(localClientNum, contextIndex, item);
	const rectDef_s &rect = item->window.rect;
	const bool horizontal = (item->window.staticFlags & WINDOW_HORIZONTAL) != 0;
	const float step = max > 0 ? ((horizontal ? rect.w : rect.h) - 50.0f) / max : 0.0f;
	return (float)list->startPos[contextIndex] * step + (horizontal ? rect.x : rect.y) + 17.0f;
}

// 00728C20  ui/ui_shared.cpp:5652 (1404224B0)
void Item_ListBox_Page(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item, int max,
                       int scrollmax, int viewmax, int delta)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	const auto advance = [delta](int pos, int limit) {
		int moved = (int)((unsigned)pos + (unsigned)delta);
		if (moved >= limit)
			moved = limit;
		return moved > 0 ? moved : 0;
	};
	list->startPos[contextIndex] = advance(list->startPos[contextIndex], scrollmax);
	if (!list->notselectable)
		Item_ListBox_SetCursorPos(localClientNum, contextIndex, item, max, viewmax, advance(list->cursorPos[contextIndex], max));
}
#endif
