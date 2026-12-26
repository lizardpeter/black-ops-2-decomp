// ui/ui_main.cpp and ui/ui_shared.cpp: timed popups and scripted item fades.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include "qcommon/threads.h"
#include "universal/q_shared.h"
#include "ui/ui_main_store.h"
#include "win32/win_shared.h"
#include <stdlib.h>

// 00712E10  ui/ui_main.cpp:4790, inlined in the Store
static void UI_UIContext_OpenToastPopup(int contextIndex, const char *icon, const char *title,
                                        const char *description, int duration)
{
	uiInfo_s &ui = store_uiRefresh_info;
	I_strncpyz(ui.toastPopupIconName, icon, sizeof(ui.toastPopupIconName));
	I_strncpyz(ui.toastPopupTitle, title, sizeof(ui.toastPopupTitle));
	I_strncpyz(ui.toastPopupDesc, description, sizeof(ui.toastPopupDesc));
	ui.toastPopupDuration = duration;
	ui.toastPopupOpened = true;
	ui.toastPopupTimeCounter = Sys_Milliseconds();

	// B1339: the menu and context must both be valid even when the UI is not initialized.
	menuDef_t *menu = ui.uiDC.menuToastPopupMenu;
	int &flags = menu->window.dynamicFlags[contextIndex];
	const bool slide = menu->openSlideSpeed > 0 && (unsigned)menu->openSlideDirection < 4;
	if (slide)
	{
		flags |= 0x20000;
		menu->slideTimeCounter = Sys_Milliseconds();
	}
	if (menu->openFadingTime > 0)
	{
		flags |= 0x80000;
		if (slide)
		{
			// B1300: as in Menus_Open, this permanently changes the shorter duration.
			if (menu->openSlideSpeed < menu->openFadingTime)
				menu->openSlideSpeed = menu->openFadingTime;
			menu->openFadingTime = menu->openSlideSpeed;
		}
		menu->fadeTimeCounter = Sys_Milliseconds();
	}
	flags &= ~0x42000;
}

// 007130A0  ui/ui_main.cpp:4901 (140403880)
void UI_OpenToastPopup(int contextIndex, LocalClientNum_t, const char *title, const char *description)
{
#ifdef T6_STORE_SP
	title = "";  // Campaign's only caller supplies a description.
#endif
	UI_UIContext_OpenToastPopup(contextIndex, "menu_mp_killstreak_select", title, description, 2700);
}

// 007224F0  ui/ui_shared.cpp:4454 (14041F4C0)
void UI_OpenToastPopup_f()
{
	const UIContextIndex_t contextIndex = Com_LocalClient_GetUIContextIndex(LOCAL_CLIENT_0);
	UI_UIContext_OpenToastPopup(contextIndex, Cmd_Argv(1), Cmd_Argv(2), Cmd_Argv(3), atoi(Cmd_Argv(4)));
}

// 00722180  ui/ui_shared.cpp:4262 (14041EE10)
void UI_FadeItem_f()
{
	const CmdArgs *args = static_cast<const CmdArgs *>(Sys_GetValue(4));
	itemDef_s *item = args->itemDef[args->nesting];
	if (!item || Cmd_Argc() == 1)
		return;
	const bool fadeOut = !I_stricmp(Cmd_Argv(1), "out");
	const UIContextIndex_t contextIndex = Com_LocalClient_GetUIContextIndex(LOCAL_CLIENT_0);
	if (Cmd_Argc() > 2 && !(item = Menu_FindItemByName(item->parent, Cmd_Argv(2))))
		return;
	// B1340: INVALID_UI_CONTEXT indexes the word before dynamicFlags.
	int &flags = item->window.dynamicFlags[contextIndex];
	flags |= WINDOW_VISIBLE | (fadeOut ? WINDOW_FADING_OUT : WINDOW_FADING_IN);
	flags &= ~(fadeOut ? WINDOW_FADING_IN : WINDOW_FADING_OUT);
}
#endif
