// ui/ui_main.cpp: opening and closing menus by name, as the Store builds inline it into other modules.
#pragma once
#ifdef T6_STORE
#include "ui/ui_shared.h"

extern "C" uiInfo_s store_uiRefresh_info;  // the one uiInfo_s (UI_GetInfo, inline here)

// 00712FB0  ui/ui_main.cpp:4876 (inlined)
static inline void UI_OpenMenu(LocalClientNum_t localClientNum, const char *menuName)
{
	Menus_OpenByName(localClientNum, &store_uiRefresh_info.uiDC, menuName);
}

// 00713000  ui/ui_main.cpp:4886 (inlined, with Menus_CloseByName)
static inline void UI_CloseMenu(LocalClientNum_t localClientNum, const char *menuName)
{
	UiContext *dc = &store_uiRefresh_info.uiDC;
	if (menuDef_t *menu = Menus_FindByName(dc, menuName))
	{
		dc->enableSlideAndFadeEffectForMenu = true;
		Menus_Close(localClientNum, dc, menu);
	}
}
#endif
