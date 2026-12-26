// ui/ui_shared.cpp, Store builds. Cursor traversal for keyboard and mouse navigation.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "ui/ui_shared.h"
#include "ui/ui_register_dvars.h"

// 0072F030  ui/ui_shared.cpp:7121 (1404255E0)
itemDef_s *Menu_SetPrevCursorItem(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu)
{
	const int old = menu->cursorItem[dc->contextIndex];
	bool wrapped = false;
	if (old < 0)
	{
		// B1316: with no prior selection the decrement below skips the last item.
		menu->cursorItem[dc->contextIndex] = menu->itemCount - 1;
		wrapped = true;
	}
	while (menu->cursorItem[dc->contextIndex] >= 0)
	{
		--menu->cursorItem[dc->contextIndex];
		if (menu->cursorItem[dc->contextIndex] < 0 && !wrapped)
		{
			menu->cursorItem[dc->contextIndex] = menu->itemCount - 1;
			wrapped = true;
		}
		if (menu->cursorItem[dc->contextIndex] < 0)
			break;
		itemDef_s *item = menu->items[menu->cursorItem[dc->contextIndex]];
		if (Item_SetFocus(localClientNum, dc, item, dc->cursor.x, dc->cursor.y))
			return menu->items[menu->cursorItem[dc->contextIndex]];
	}
	menu->cursorItem[dc->contextIndex] = old;
	return nullptr;
}

// 0072F280  ui/ui_shared.cpp:7162 (140425700)
itemDef_s *Menu_SetNextCursorItem(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu, int usedTab)
{
	if (Dvar_GetBool(ui_ignoreMousePos))
	{
		int old;
		if (Dvar_GetInt(ui_prevTextEntryBox) == -1)
		{
			old = menu->cursorItem[dc->contextIndex];
			Dvar_SetInt(ui_prevTextEntryBox, old);
		}
		else
			old = Dvar_GetInt(ui_prevTextEntryBox);

		if (old == -1)
			old = menu->cursorItem[dc->contextIndex] = 0;
		while (Dvar_GetInt(ui_prevTextEntryBox) < menu->itemCount)
		{
			const int i = Dvar_GetInt(ui_prevTextEntryBox) + 1;
			Dvar_SetInt(ui_prevTextEntryBox, i);
			menu->cursorItem[dc->contextIndex] = i;
			if (i >= menu->itemCount)
			{
				if (!usedTab)
				{
					Dvar_SetInt(ui_prevTextEntryBox, old);
					menu->cursorItem[dc->contextIndex] = old;
					return menu->items[old];
				}
				// B1317: Tab resumes at 1 and can loop forever if no such field can take focus.
				Dvar_SetInt(ui_prevTextEntryBox, 0);
				continue;
			}
			itemDef_s *item = menu->items[i];
			editFieldDef_s *edit = Item_GetEditFieldDef(item);
			if (edit && edit->maxCharsGotoNext &&
			    Item_SetFocus(localClientNum, dc, item, item->window.rect.x, item->window.rect.y))
				return menu->items[i];
		}
		menu->cursorItem[dc->contextIndex] = old;
		return nullptr;
	}

	const int old = menu->cursorItem[dc->contextIndex];
	bool wrapped = false;
#ifdef T6_STORE_SP
	// Campaign starts at item 1 for a new selection, even with a nonempty menu.
	if (old == -1)
#else
	if (old == -1 && menu->itemCount <= 0)
#endif
	{
		menu->cursorItem[dc->contextIndex] = 0;
		wrapped = true;
	}
	while (menu->cursorItem[dc->contextIndex] < menu->itemCount)
	{
		++menu->cursorItem[dc->contextIndex];
		if (menu->cursorItem[dc->contextIndex] >= menu->itemCount)
		{
			// B1318: leaves the cursor past the end and may read items[-1].
			if (wrapped)
				return menu->items[old];
			wrapped = true;
			menu->cursorItem[dc->contextIndex] = 0;
		}
		itemDef_s *item = menu->items[menu->cursorItem[dc->contextIndex]];
		if (Item_SetFocus(localClientNum, dc, item, dc->cursor.x, dc->cursor.y))
			return menu->items[menu->cursorItem[dc->contextIndex]];
	}
	menu->cursorItem[dc->contextIndex] = old;
	return nullptr;
}
#endif
