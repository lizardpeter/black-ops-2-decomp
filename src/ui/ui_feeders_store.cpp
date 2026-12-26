// ui/ui_feeders.cpp: Store dynamic menus. The first three columns are reserved by the menu.
#define T6_SOURCE "ui/ui_feeders.cpp"
#ifdef T6_STORE
#include <xmmintrin.h>
#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "t6_static.h"
#include "ui/ui_shared.h"

enum { FEEDER_DYNAMIC_MENU = 54, FIRST_DATA_COLUMN = 3 };
static_assert(offsetof(MenuRow, onFocusEventName) == 0x10 && offsetof(MenuRow, status) == 0x1C &&
              offsetof(MenuRow, name) == 0x20 && offsetof(MenuCell, stringValue) == 8, "dynamic menu rows");

static bool DynamicMenuHasText(const listBoxDef_s *list, int index)
{
	for (int i = FIRST_DATA_COLUMN; i < list->numColumns; ++i)
	{
		const char *text = list->rows[index].cells[i].stringValue;
		if (text && *text)
			return true;
	}
	return false;
}

// 0070B8A0  ui/ui_feeders.cpp:1177 (1403F44D0)
bool UI_OverrideKeyPress(LocalClientNum_t client, UIContextIndex_t contextIndex, itemDef_s *item, int key)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	if (!UI_FeederCount(client, contextIndex, list->special, list) ||
	    _mm_cvttss_si32(_mm_set_ss(list->special)) != FEEDER_DYNAMIC_MENU)
		return false;
	const int pos = list->cursorPos[contextIndex];
	const int count = UI_FeederCount(client, contextIndex, FEEDER_DYNAMIC_MENU, list);
	const int view = Item_ListBox_Viewmax(client, contextIndex, item);
	int row;
	switch (key)
	{
	case 20: case 28:  // K_DPAD_UP, K_APAD_UP
		row = pos - 1;
		if (pos == 0)
			row = count - 1;  // B1308: wrapping skips the content check in both directions.
		else
		{
			while (row >= 0 && !DynamicMenuHasText(list, row))
				--row;
			if (row < 0)
				return false;
		}
		break;
	case 21: case 29:  // K_DPAD_DOWN, K_APAD_DOWN
		row = pos + 1;
		if (row == count)
			row = 0;
		else
		{
			while (row < count && !DynamicMenuHasText(list, row))
				++row;
			if (row >= count)
				return false;
		}
		break;
	default:
		return false;
	}
	Item_ListBox_SetCursorPos(client, contextIndex, item, count, view, row);
	return true;
}

static listBoxDef_s *DynamicMenuFeeder(itemDef_s *item)
{
	return Item_GetListBoxDef(Menu_GetMatchingItemByNumber(item->parent, 0, "dynamic_menu_feeder"));
}

static void AddDynamicMenuRow(itemDef_s *item, const char *eventName, const char *onFocusEventName, bool extended,
                              int status, int numArgs, const char *args[])
{
	listBoxDef_s *list = DynamicMenuFeeder(item);
	if (list->rowCount == list->maxRows)
		return;
	MenuRow &row = list->rows[list->rowCount];
	I_strncpyz(row.eventName, eventName, 32);
	if (extended)
		I_strncpyz(row.onFocusEventName, onFocusEventName, 32);
	row.name = list->rowCount;
	row.status = status;
	for (int col = FIRST_DATA_COLUMN, i = 0; col < list->numColumns && i < numArgs; ++col, ++i)
	{
		MenuCell &cell = row.cells[col];
		const char *value = args[i];
		switch (cell.type)
		{
		case 1: case 4: case 7:
			value = UI_SafeTranslateString(value);
			break;
		}
		I_strncpyz(cell.stringValue, value, cell.maxChars);
	}
	++list->rowCount;
}

// 0070BE90  ui/ui_feeders.cpp:1640 (1403F4EE0)
void UI_AddToFeeder(itemDef_s *item, const char *eventName, int numArgs, const char *args[])
{
	AddDynamicMenuRow(item, eventName, nullptr, false, 0, numArgs, args);
}

// 0070C030  ui/ui_feeders.cpp:1679 (1403F5110)
void UI_AddToFeederExtended(itemDef_s *item, const char *eventName, const char *onFocusEventName, bool disabled,
                            int numArgs, const char *args[])
{
	AddDynamicMenuRow(item, eventName, onFocusEventName, true, disabled, numArgs, args);
}

// 0070C2B0  ui/ui_feeders.cpp:1744 (1403F53A0)
void UI_ClearFeeder(UIContextIndex_t contextIndex, itemDef_s *item, bool resetCursor)
{
	listBoxDef_s *list = DynamicMenuFeeder(item);
	if (resetCursor)
		list->cursorPos[contextIndex] = 0;
	while (list->rowCount > 0)
	{
		MenuRow &row = list->rows[list->rowCount - 1];
		for (int col = 0; col < list->numColumns; ++col)
			I_strncpyz(row.cells[col].stringValue, "", row.cells[col].maxChars);
		// B1309: both event fields survive, and UI_AddToFeeder only replaces the first.
		row.name = 0;
		row.status = 0;
		--list->rowCount;
	}
}
#endif

#if defined(T6_STORE) && !defined(T6_STORE_SP)
#undef T6_SOURCE
#define T6_SOURCE "ui/ui_playlists.cpp"
T6_STATIC int numGametypes T6_AT("", "numGametypes");
#undef T6_SOURCE
#define T6_SOURCE "ui/ui_feeders.cpp"
extern const dvar_t *ui_currentNetMap;
extern const dvar_t *store_uiGameTypeIndex;
void UI_OverrideCursorPos_Maps(UIContextIndex_t contextIndex, listBoxDef_s *list);

// 140408FD0, ui/ui_main.cpp. Descriptive name: refresh the flag used by feeder 4, returning the visible count.
int UI_MapCountByGameType()
{
	const unsigned mask = 1u << (Dvar_GetInt(store_uiGameTypeIndex) & 31);
	int count = 0;
	for (int i = 0; i < sharedUiInfo.mapCount; ++i)
	{
		mapInfo &map = sharedUiInfo.mapList[i];
		map.active = (map.gameTypeMask & mask) != 0;
		count += map.active;
	}
	return count;
}

// 0070B7F0, inlined at 1403F49AB
static void UI_OverrideCursorPos_Servers(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item, listBoxDef_s *list)
{
	int &cursor = list->cursorPos[index];
	int &start = list->startPos[index];
	int &end = list->endPos[index];
	if (end == 0)
	{
		cursor = 0;
		return;
	}
	if (cursor < start)
		cursor = start;
	if (cursor >= end)
		cursor = end - 1;
	serverStatus_s &status = sharedUiInfo.serverStatus;
	if (status.currentServer >= status.numDisplayServers)
		status.currentServer = status.numDisplayServers > 0 ? status.numDisplayServers - 1 : 0;
	if (status.currentServer < 0 || cursor < start || cursor > end)
		return;
	const int delta = status.currentServer - cursor;
	const int max = Item_ListBox_MaxScroll(client, index, item);
	const int proposed = start + delta;
	start = proposed < 0 ? 0 : proposed > max ? max : proposed;
	end += delta;  // B1314: the end takes the full movement even if the start hit a boundary.
	cursor = status.currentServer;
}

// 0070BB60  ui/ui_feeders.cpp (1403F4780)
void UI_OverrideCursorPos(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	int &cursor = list->cursorPos[index];
	const int feeder = _mm_cvttss_si32(_mm_set_ss(list->special));
	switch (feeder)
	{
	case 1:
		UI_OverrideCursorPos_Maps(index, list);
		return;
	case 2:
		UI_OverrideCursorPos_Servers(client, index, item, list);
		return;
	case 4:
	{
		const int selected = Dvar_GetInt(ui_currentNetMap);
		int active = 0;
		for (int i = 0; i < sharedUiInfo.mapCount; ++i)
		{
			if (!sharedUiInfo.mapList[i].active)
				continue;
			if (i == selected)
			{
				cursor = active;
				return;
			}
			++active;
		}
		cursor = 0;
		return;
	}
	case 27:
		if (!numGametypes)
			cursor = 0;
		else if (cursor >= numGametypes)
			cursor = numGametypes - 1;
		return;
	case FEEDER_DYNAMIC_MENU:
		if (cursor < 0 || cursor >= list->rowCount || !DynamicMenuHasText(list, cursor))
			cursor = 0;
		return;
	case 51: case 55: case 63:
		return;
	default:
		const int count = UI_FeederCount(client, index, feeder == 68 ? 68.0f : list->special, list);
		if (cursor >= count || cursor < 0)
		{
			cursor = 0;
			list->startPos[index] = 0;
		}
		return;
	}
}
#endif
