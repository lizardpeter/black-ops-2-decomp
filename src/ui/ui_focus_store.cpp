// ui/ui_shared.cpp, Store builds. Focus, mouse scripts and hit testing.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include "t6_static.h"
#include "universal/q_shared.h"
#include "ui/ui_shared.h"

T6_STATIC itemDef_s *itemCapture T6_AT("", "itemCapture");
extern int g_waitingForKey;

itemDef_s *Menu_ClearFocus(LocalClientNum_t, UiContext *, menuDef_t *);
void Item_RunEventScript(LocalClientNum_t, UiContext *, itemDef_s *, const char *);
void UI_OverrideCursorPos(LocalClientNum_t, UIContextIndex_t, itemDef_s *);
bool Menu_IsMenuOpenAndVisible(LocalClientNum_t, const char *);
void Item_ListBox_MouseEnter(LocalClientNum_t, UIContextIndex_t, itemDef_s *, float, float);
rectDef_s *Item_CorrectedTextRect(UIContextIndex_t, itemDef_s *);

// Descriptive names for the mouse and forced visibility flags used here.
enum { WINDOW_MOUSEOVER = 1, WINDOW_MOUSEOVERTEXT = 0x40, WINDOW_FORCED = 0x4000 };

static bool HasFocus(const windowDef_t &window, UIContextIndex_t index)
{
	const int flags = WINDOW_VISIBLE | WINDOW_HAS_FOCUS;
	return (window.dynamicFlags[index] & flags) == flags;
}

static bool OverText(const textDef_s *text, UIContextIndex_t index, float x, float y)
{
	rectDef_s rect = text->textRect[index];
	rect.y -= rect.h;
	return Rect_ContainsPoint(index, &rect, x, y) != 0;
}

// 0072D910  ui/ui_shared.cpp:4895 (140420F60)
int Item_SetFocus(LocalClientNum_t client, UiContext *dc, itemDef_s *item, float x, float y)
{
	if (!item || (item->window.staticFlags & WINDOW_DECORATION) ||
	    !(item->window.dynamicFlags[dc->contextIndex] & WINDOW_VISIBLE))
		return 0;
	if (HasFocus(item->window, dc->contextIndex) && Item_IsVisible(client, dc->contextIndex, item))
		return 1;

	menuDef_t *menu = item->parent;
	if (menu && !HasFocus(menu->window, dc->contextIndex))
	{
		menuDef_t *focused = Menu_GetFocused(dc);
		if (focused && Rect_ContainsPoint(dc->contextIndex, &focused->window.rect, x, y) &&
		    Rect_ContainsPoint(dc->contextIndex, &menu->window.rect, x, y))
			return 0;
	}
	if ((item->dvarFlags & 3) && !Item_EnableShowViaDvar(item, 1))
		return 0;
	if (!Item_IsVisible(client, dc->contextIndex, item))
		return 0;

	itemDef_s *previous = Menu_ClearFocus(client, dc, item->parent);
	if (item->type == 1)
	{
		if (OverText(item->typeData.textDef, dc->contextIndex, x, y))
			item->window.dynamicFlags[dc->contextIndex] |= WINDOW_HAS_FOCUS;
		else if (previous)
		{
			// B1324: the old item regains focus, but the new one receives the event and cursor.
			previous->window.dynamicFlags[dc->contextIndex] |= WINDOW_HAS_FOCUS;
			Item_RunEventScript(client, dc, item, "onFocus");
		}
	}
	else
	{
		item->window.dynamicFlags[dc->contextIndex] |= WINDOW_HAS_FOCUS;
		Item_RunEventScript(client, dc, item, "onFocus");
	}

	// B1325: a detached item passes the overlap test but has no parent here.
	for (int i = 0; i < menu->itemCount; ++i)
	{
		if (menu->items[i] == item)
		{
			menu->cursorItem[dc->contextIndex] = i;
			break;
		}
	}
	if (item->type == ITEM_TYPE_LISTBOX)
	{
		listBoxDef_s *list = Item_GetListBoxDef(item);
		UI_OverrideCursorPos(client, dc->contextIndex, item);
		if (list && list->cursorPos[dc->contextIndex] >= 0)
		{
			if (item->parent->window.name && Menu_IsMenuOpenAndVisible(client, item->parent->window.name))
				Item_RunEventScript(client, dc, item, "onListboxSelectionChange");
			UI_FeederSelection(client, dc->contextIndex, list->special, list->cursorPos[dc->contextIndex]);
		}
	}
	return 1;
}

// 0072E020  ui/ui_shared.cpp:5477 (140422080)
void Item_MouseEnter(LocalClientNum_t client, UiContext *dc, itemDef_s *item, float x, float y)
{
	const focusItemDef_s *focus = Item_GetFocusItemDef(item);
	const textDef_s *text = Item_GetTextDef(item);
	if (!text || !focus)
		return;
	rectDef_s rect = text->textRect[dc->contextIndex];
	rect.y -= rect.h;
	if ((item->dvarFlags & 3) && !Item_EnableShowViaDvar(item, 1))
		return;
	if (!Item_IsVisible(client, dc->contextIndex, item))
		return;
	const int flags = item->window.dynamicFlags[dc->contextIndex];
	const bool overText = Rect_ContainsPoint(dc->contextIndex, &rect, x, y) != 0;
	if (overText)
	{
		if (!(flags & WINDOW_MOUSEOVERTEXT) && focus->mouseEnterText)
		{
			Item_RunScript(client, dc, item, focus->mouseEnterText);
			item->window.dynamicFlags[dc->contextIndex] |= WINDOW_MOUSEOVERTEXT;
		}
	}
	else if ((flags & WINDOW_MOUSEOVERTEXT) && focus->mouseExitText)
	{
		Item_RunScript(client, dc, item, focus->mouseExitText);
		item->window.dynamicFlags[dc->contextIndex] &= ~WINDOW_MOUSEOVERTEXT;
	}
	if (!(flags & WINDOW_MOUSEOVER) && focus->mouseEnter)
	{
		Item_RunScript(client, dc, item, focus->mouseEnter);
		item->window.dynamicFlags[dc->contextIndex] |= WINDOW_MOUSEOVER;
	}
	if (!overText && item->type == ITEM_TYPE_LISTBOX)
		Item_ListBox_MouseEnter(client, dc->contextIndex, item, x, y);
}

// 007232B0  Item_MouseLeave (inlined)
static void Item_MouseLeave(LocalClientNum_t client, UiContext *dc, itemDef_s *item)
{
	if (focusItemDef_s *focus = Item_GetFocusItemDef(item))
	{
		if (item->window.dynamicFlags[dc->contextIndex] & WINDOW_MOUSEOVERTEXT)
		{
			Item_RunScript(client, dc, item, focus->mouseExitText);
			item->window.dynamicFlags[dc->contextIndex] &= ~WINDOW_MOUSEOVERTEXT;
		}
		Item_RunScript(client, dc, item, focus->mouseExit);
		item->window.dynamicFlags[dc->contextIndex] &= ~(WINDOW_LB_LEFTARROW | WINDOW_LB_RIGHTARROW);
	}
}

// 0072F5F0  ui/ui_shared.cpp:10724 (14042E180)
int Menu_HandleMouseMove(LocalClientNum_t client, UiContext *dc, menuDef_t *menu)
{
	const int visible = WINDOW_VISIBLE | WINDOW_FORCED;
	if (!dc->isCursorVisible || !menu || menu->ui3dWindowId >= 0 ||
	    !(menu->window.dynamicFlags[dc->contextIndex] & visible) || itemCapture || g_waitingForKey)
		return 0;
	for (int i = 0; i < menu->itemCount; ++i)
	{
		const itemDef_s *item = menu->items[i];
		if (item->type == 0 && item->animInfo && item->animInfo->animating)
			return 0;
	}

	const float x = dc->cursor.x, y = dc->cursor.y;
	itemDef_s *focusItem = nullptr;
	bool focusSet = false;
	// Process exits first so an overlapping item can receive an enter after the previous item leaves.
	for (int pass = 0; pass < 2; ++pass)
	{
		for (int i = menu->itemCount - 1; i >= 0; --i)
		{
			if (!(menu->items[i]->window.dynamicFlags[dc->contextIndex] & visible))
				continue;
			if ((menu->items[i]->dvarFlags & 3) && !Item_EnableShowViaDvar(menu->items[i], 1))
				continue;
			if ((menu->items[i]->dvarFlags & 12) && !Item_EnableShowViaDvar(menu->items[i], 4))
				continue;
			if (!Item_IsVisible(client, dc->contextIndex, menu->items[i]))
				continue;

			itemDef_s *item = menu->items[i];
			if (!focusItem && HasFocus(item->window, dc->contextIndex))
			{
				focusItem = item;
				if (item->window.modal)
					focusSet = true;
			}
			if (!Rect_ContainsPoint(dc->contextIndex, &item->window.rect, x, y))
			{
				if (menu->items[i]->window.dynamicFlags[dc->contextIndex] & WINDOW_MOUSEOVER)
				{
					Item_MouseLeave(client, dc, menu->items[i]);
					if (menu->items[i])
						menu->items[i]->window.dynamicFlags[dc->contextIndex] &= ~WINDOW_MOUSEOVER;
				}
				continue;
			}
			if (!pass)
				continue;
			item = menu->items[i];
			if (item->type == 1 && Item_GetTextDef(item)->text &&
			    !Rect_ContainsPoint(dc->contextIndex, Item_CorrectedTextRect(dc->contextIndex, item), x, y))
				continue;
			const int flags = item->window.dynamicFlags[dc->contextIndex];
			if (!(flags & WINDOW_VISIBLE) || (flags & WINDOW_FADING_OUT))
				continue;
			Item_MouseEnter(client, dc, item, x, y);
			item->window.dynamicFlags[dc->contextIndex] |= WINDOW_MOUSEOVER;
			if (!focusSet && Item_SetFocus(client, dc, item, x, y))
			{
				focusSet = true;
				focusItem = item;
			}
		}
	}
	if (focusSet)
		return 1;
	if (focusItem && !Rect_ContainsPoint(dc->contextIndex, &focusItem->window.rect, x, y))
		Menu_ClearFocus(client, dc, menu);
	return 0;
}
#endif
