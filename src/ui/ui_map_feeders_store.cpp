// ui_mp/ui_feeders_mp.cpp: Store MP and Zombies map selection and preview.
#define T6_SOURCE "ui_mp/ui_feeders_mp.cpp"
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "ui/ui_register_dvars.h"
#include "ui/ui_shared.h"

extern "C" unsigned int store_143ED8224;  // sGameModeState
bool Content_PlayerHasDLCForMapPackIndex(dlcIndex_t index);
void Dvar_SetString(const dvar_t *dvar, const char *value);

static bool UI_MapVisible(const mapInfo &map, bool showDLC)
{
	return showDLC ? Content_PlayerHasDLCForMapPackIndex(map.mapPackTypeIndex)
	               : map.mapPackTypeIndex == CONTENT_ORIGINAL_MAP_INDEX;
}

// 0070C7F0  ui_mp/ui_feeders_mp.cpp:172 (1403F6B10)
int UI_GetMapCount()
{
	const bool showDLC = Dvar_GetBool(ui_showDLCMaps);
	int count = 0;
	for (int i = 0; i < sharedUiInfo.mapCount; ++i)
		if (UI_MapVisible(sharedUiInfo.mapList[i], showDLC))
			++count;
	return count;
}

// 0070C980  ui_mp/ui_feeders_mp.cpp:246 (1403F6D10)
int UI_GetMapIdForNum(int num)
{
	const bool showDLC = Dvar_GetBool(ui_showDLCMaps);
	int visible = 0;
	for (int i = 0; i < sharedUiInfo.mapCount; ++i)
	{
		if (!UI_MapVisible(sharedUiInfo.mapList[i], showDLC))
			continue;
		if (num == visible)
			return i;
		++visible;
	}
	return 0;  // B1313: a missing entry falls back to the first unfiltered map.
}

// 0070D170  ui_mp/ui_feeders_mp.cpp:1500 (1403F74D0)
char *UI_GetMapLoadNameForCurrentIndex(int index)
{
	return sharedUiInfo.mapList[UI_GetMapIdForNum(index)].mapLoadName;
}

static const char *UI_MapPreviewName()
{
	if (!ui_preview)
		return "";
	if (ui_preview->type == DVAR_TYPE_ENUM)
	{
		const auto &domain = ui_preview->domain.enumeration;
		return domain.stringCount ? domain.strings[ui_preview->current.integer] : "";
	}
	return ui_preview->current.string;
}

// 0070D220  ui_mp/ui_feeders_mp.cpp:1534 (1403F75B0)
void UI_OverrideCursorPos_Maps(UIContextIndex_t contextIndex, listBoxDef_s *list)
{
	const int count = UI_GetMapCount();
	int &pos = list->cursorPos[contextIndex];
	const bool split = (store_143ED8224 & 4) != 0;  // GAMEMODE_LOCAL_SPLITSCREEN
	const int mapIndex = split ? UI_GetMapIdForNum(pos) : 0;
	if (pos >= count)
		pos = mapIndex;
	if (!count)
	{
		pos = 0;
		Dvar_SetString(ui_preview, "");
	}
	else if (Dvar_GetBool(ui_mapPackChanged))
	{
		pos = 0;
		Dvar_SetBool(ui_mapPackChanged, false);
	}
	else
	{
		const char *name = UI_GetMapLoadNameForCurrentIndex(pos);
		if (I_strcmp(UI_MapPreviewName(), name))
			Dvar_SetString(ui_preview, UI_GetMapLoadNameForCurrentIndex(pos));
	}
}
#endif
