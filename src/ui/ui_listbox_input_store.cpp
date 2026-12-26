// ui/ui_shared.cpp: Store list box keyboard, mouse and gamepad input.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include <xmmintrin.h>
#include "client/keycodes.h"
#include "t6_static.h"
#include "universal/q_shared.h"
#include "ui/ui_shared.h"

T6_STATIC int lastListBoxClickTime T6_AT("", "lastListBoxClickTime");
void UI_OverrideCursorPos(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item);
bool UI_OverrideKeyPress(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item, int key);
void Item_RunEventScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char *eventName);
void Script_FeederTop(LocalClientNum_t, UiContext *, itemDef_s *, const char **);
void Script_FeederBottom(LocalClientNum_t, UiContext *, itemDef_s *, const char **);

// Additional keyNum_t values used here (CoDMPServer_PC PDB).
enum
{
	K_BUTTON_A = 1,
	K_DPAD_UP = 20, K_DPAD_DOWN, K_DPAD_LEFT, K_DPAD_RIGHT,
	K_APAD_UP = 28, K_APAD_DOWN, K_APAD_LEFT, K_APAD_RIGHT,
	K_SPACE = 32,
	K_KP_HOME = 0xB6, K_KP_PGUP = 0xB8, K_KP_END = 0xBC, K_KP_PGDN = 0xBE,
	K_MOUSE1 = 0xC8, K_MOUSE2,
};

static int AddDelta(int pos, int delta)
{
	return (int)((unsigned)pos + (unsigned)delta);
}

// 00728CC0  ui/ui_shared.cpp:5665 (140422550). Selectable lists wrap. Non-selectable lists stop at the ends.
void Item_ListBox_Scroll(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item, int max,
                         int scrollmax, int viewmax, int delta)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	if (list->notselectable)
	{
		const int next = AddDelta(list->startPos[contextIndex], delta);
		if (next <= scrollmax && next >= 0)
			list->startPos[contextIndex] = next;
		return;
	}
	const int next = AddDelta(list->cursorPos[contextIndex], delta);
	const int pos = next > max ? 0 : next < 0 ? max : next;
	Item_ListBox_SetCursorPos(localClientNum, contextIndex, item, max, viewmax, pos);
}

static void ListBoxSelectMouseRow(LocalClientNum_t client, UIContextIndex_t index, listBoxDef_s *list)
{
	const int row = list->mousePos;
	// B1305: a missing prior selection skips the upper bound check.
	if (row >= 0 && (list->cursorPos[index] < 0 || row < UI_FeederCount(client, index, list->special, list)))
		list->cursorPos[index] = row;
}

static int ListBoxClick(LocalClientNum_t client, UiContext *dc, itemDef_s *item, listBoxDef_s *list, int key)
{
	const UIContextIndex_t index = dc->contextIndex;
	if (item->window.modal)
	{
		if (!Rect_ContainsPoint(index, &item->window.rect, dc->cursor.x, dc->cursor.y))
			return 0;
		ListBoxSelectMouseRow(client, index, list);
		if (key == K_MOUSE1)
			Item_RunEventScript(client, dc, item, "doubleClick");
	}
	else
	{
		// B1306: all list boxes share the same 300ms click window, including right clicks.
		if (dc->realTime < lastListBoxClickTime)
		{
			const GenericEventHandler *event = item->onEvent;
			while (event && I_stricmp(event->name, "doubleClick"))
				event = event->next;
			const int cursor = list->cursorPos[index];
			if (event && key == K_MOUSE1 && cursor == list->mousePos && cursor >= list->startPos[index] &&
			    cursor < list->endPos[index])
				Item_RunEventScript(client, dc, item, "doubleClick");
		}
		lastListBoxClickTime = AddDelta(dc->realTime, 300);
		if (list->cursorPos[index] != list->mousePos)
		{
			ListBoxSelectMouseRow(client, index, list);
			UI_FeederSelection(client, index, list->special, list->cursorPos[index]);
		}
	}
	if (key == K_MOUSE2)
		Item_RunEventScript(client, dc, item, "RightClick");
	return 1;
}

// 0072E200  ui/ui_shared.cpp:5729 (1404226F0). The last two parameters are unused in Store.
int Item_ListBox_HandleKey(LocalClientNum_t client, UiContext *dc, itemDef_s *item, int key, int, int)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	if (!list)
		return 0;
	const focusItemDef_s *focus = Item_GetFocusItemDef(item);
	const UIContextIndex_t index = dc->contextIndex;
	const bool active = dc->isCursorVisible &&
	                    (item->window.modal || Rect_ContainsPoint(index, &item->window.rect, dc->cursor.x, dc->cursor.y));
	const int last = AddDelta(UI_FeederCount(client, index, list->special, list), -1);
	const int max = last > 0 ? last : 0;
	const int flags = item->window.dynamicFlags[index];
	if (!active || !(flags & WINDOW_HAS_FOCUS))
		return 0;
	UI_OverrideCursorPos(client, index, item);
	const int scrollmax = Item_ListBox_MaxScroll(client, index, item);
	const int view = Item_ListBox_Viewmax(client, index, item);
	if (item->window.staticFlags & WINDOW_HORIZONTAL)
	{
		const bool left = key == K_APAD_LEFT || key == K_DPAD_LEFT || key == K_LEFTARROW || key == K_KP_LEFTARROW;
		const bool right = key == K_APAD_RIGHT || key == K_DPAD_RIGHT || key == K_RIGHTARROW || key == K_KP_RIGHTARROW;
		if (left || right)
		{
			const int step = list->usePaging && (key == K_DPAD_LEFT || key == K_DPAD_RIGHT) ? view : 1;
			const int limit = list->notselectable ? scrollmax : max;
			const int from = list->notselectable ? list->startPos[index] : list->cursorPos[index];
			int pos = AddDelta(from, left ? -step : step);
			if (left && pos < 0)
				pos = 0;
			if (right && pos > limit)
				pos = limit;
			if (list->notselectable)
				list->startPos[index] = pos;
			else
				Item_ListBox_SetCursorPos(client, index, item, scrollmax, view, pos);
			return 1;
		}
	}
	else
	{
		if (UI_OverrideKeyPress(client, index, item, key))
			return 1;
		switch (key)
		{
		case K_DPAD_UP: case K_APAD_UP: case K_UPARROW: case K_KP_UPARROW: case K_MWHEELUP:
			if (key == K_DPAD_UP && list->usePaging)
				Item_ListBox_Page(client, index, item, max, scrollmax, view, -view);
			else
				Item_ListBox_Scroll(client, index, item, max, scrollmax, view, -1);
			return 1;
		case K_DPAD_DOWN: case K_APAD_DOWN: case K_DOWNARROW: case K_KP_DOWNARROW: case K_MWHEELDOWN:
			if (key == K_DPAD_DOWN && list->usePaging)
				Item_ListBox_Page(client, index, item, max, scrollmax, view, view);
			else
				Item_ListBox_Scroll(client, index, item, max, scrollmax, view, 1);
			return 1;
		}
	}

	switch (key)
	{
	case K_BUTTON_A: case K_MOUSE1: case K_MOUSE2:
	{
		int &start = list->startPos[index];
		if (flags & (WINDOW_LB_LEFTARROW | WINDOW_LB_RIGHTARROW | WINDOW_LB_PGUP | WINDOW_LB_PGDN))
		{
			// The arrows take precedence over the track if several flags are set.
			const bool arrow = flags & (WINDOW_LB_LEFTARROW | WINDOW_LB_RIGHTARROW);
			const bool backward = flags & (arrow ? WINDOW_LB_LEFTARROW : WINDOW_LB_PGUP);
			const int amount = arrow ? 1 : view;
			start = AddDelta(start, backward ? -amount : amount);
			if (backward && start < 0)
				start = 0;
			if (!backward && start > scrollmax)
				start = scrollmax;
			return 1;
		}
		if (flags & WINDOW_LB_THUMB)
			return 1;
		return ListBoxClick(client, dc, item, list, key);
	}
	case K_HOME: case K_KP_HOME:
		Script_FeederTop(client, dc, item, nullptr);
		return 1;
	case K_END: case K_KP_END:
		Script_FeederBottom(client, dc, item, nullptr);
		return 1;
	case K_PGUP: case K_KP_PGUP: case K_PGDN: case K_KP_PGDN:
		Item_ListBox_Page(client, index, item, max, scrollmax, view, key == K_PGUP || key == K_KP_PGUP ? -view : view);
		return 1;
	case K_SPACE: case K_ENTER:
		Item_RunEventScript(client, dc, item, "doubleClick");
		return 1;
	default:
		for (ItemKeyHandler *handler = focus->onKey; handler; handler = handler->next)
		{
			if (handler->key != key)
				continue;
			Item_RunSingleEventScript(client, dc, item, handler->keyScript);
			return 1;
		}
		return 0;
	}
}

// 0072EAF0  ui/ui_shared.cpp:6736 (140424AF0)
void Scroll_ListBox_AutoFunc(LocalClientNum_t, UiContext *dc, void *data)
{
	auto *scroll = static_cast<scrollInfo_s *>(data);
	if (dc->realTime > scroll->nextScrollTime)
	{
		Item_ListBox_HandleKey(LOCAL_CLIENT_0, dc, scroll->item, scroll->scrollKey, 1, 0);
		scroll->nextScrollTime = AddDelta(dc->realTime, scroll->adjustValue);
	}
	if (dc->realTime > scroll->nextAdjustTime)
	{
		scroll->nextAdjustTime = AddDelta(dc->realTime, 150);
		if (scroll->adjustValue > 20)
			scroll->adjustValue -= 40;
	}
}

// 0072EB50  ui/ui_shared.cpp:6762 (140424B60)
void Scroll_ListBox_ThumbFunc(LocalClientNum_t client, UiContext *dc, void *data)
{
	if (!dc->isCursorVisible)
		return;
	auto *scroll = static_cast<scrollInfo_s *>(data);
	itemDef_s *item = scroll->item;
	listBoxDef_s *list = Item_GetListBoxDef(item);
	if (!list)
		return;

	const bool horizontal = (item->window.staticFlags & WINDOW_HORIZONTAL) != 0;
	float &start = horizontal ? scroll->xStart : scroll->yStart;
	const float &cursor = horizontal ? dc->cursor.x : dc->cursor.y;
	if (start < cursor || start > cursor)
	{
		const rectDef_s &rect = item->window.rect;
		const float pos = (horizontal ? rect.x : rect.y) + 17.0f;
		const float length = (horizontal ? rect.w : rect.h) - 50.0f;
		const int max = Item_ListBox_MaxScroll(client, dc->contextIndex, item);
		const int offset = _mm_cvttss_si32(_mm_set_ss((cursor - pos - 8.0f) * max / length));
		list->startPos[dc->contextIndex] = offset < 0 ? 0 : offset > max ? max : offset;
		start = cursor;
	}
	else if (horizontal)
		return;  // B1307: an unmoved horizontal thumb skips repeat processing, a vertical one does not.
	Scroll_ListBox_AutoFunc(client, dc, scroll);
}
#endif
