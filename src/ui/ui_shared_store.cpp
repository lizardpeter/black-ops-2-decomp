// ui/ui_shared.cpp, Store build: the commands of a menu's event scripts. The table at 140901520, rows of {command,
// handler}, names them. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include <cstdlib>
#include <cstring>

#include "gfx_d3d/r_store_local.h"
#include "ui/ui_shared.h"
#include "universal/com_memory.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

extern int store_140E61798;  // 10: in a game (CL_LocalClientIsInGame's test, inline here)

typedef void (*TextCallback)(LocalClientNum_t, ControllerIndex_t, itemDef_s *, const char *);
typedef bool (*StringCompare)(const char *, const char *);

bool Script_ExecIfStringsEqual(const char *dvarValue, const char *testValue);
bool Script_ExecIfIntsEqual(const char *dvarValue, const char *testValue);
bool Script_ExecIfFloatsEqual(const char *dvarValue, const char *testValue);
void Script_AddTextWrapper(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, itemDef_s *item,
                           const char *text);
void Cbuf_ExecuteBufferUI(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, itemDef_s *item,
                          const char *buffer);
void Script_ConditionalExecHandler(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args,
                                   StringCompare compare, TextCallback textCallback);
void Script_ConditionalResponseHandler(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item,
                                       const char **args, StringCompare compare);

// ui_utils.cpp
static inline void Window_AddDynamicFlags(UIContextIndex_t contextIndex, windowDef_t *w, int flags)
{
	w->dynamicFlags[contextIndex] |= flags;
}
static inline void Window_RemoveDynamicFlags(UIContextIndex_t contextIndex, windowDef_t *w, int flags)
{
	if (flags & WINDOW_VISIBLE)
		flags |= WINDOW_HAS_FOCUS;
	w->dynamicFlags[contextIndex] &= ~flags;
}

// 0071F200  ui/ui_shared.cpp:1100 (1404188F0)
void Script_SetBackground(LocalClientNum_t, UiContext *, itemDef_s *item, const char **args)
{
	char name[1024];
	if (String_Parse(args, name, sizeof(name)))
		item->window.background = name[0] ? Material_RegisterHandle(name, item->imageTrack, true, -1)
		                                  : rgp.defaultMaterial;
}

// 0071FBA0  ui/ui_shared.cpp:1440, inline
static inline void Menu_ShowItemByName(UIContextIndex_t contextIndex, menuDef_t *menu, const char *p, int bShow)
{
	const int count = Menu_ItemsMatchingGroup(menu, p);
	for (int i = 0; i < count; ++i)
	{
		itemDef_s *item = Menu_GetMatchingItemByNumber(menu, i, p);
		if (!item)
			continue;
		if (bShow)
			Window_AddDynamicFlags(contextIndex, &item->window, WINDOW_VISIBLE);
		else
			Window_RemoveDynamicFlags(contextIndex, &item->window, WINDOW_VISIBLE);
	}
}

// 0071FC00  ui/ui_shared.cpp:1458, inline
static inline void Menu_FadeItemByName(UIContextIndex_t contextIndex, menuDef_t *menu, const char *p, int fadeOut)
{
	const int count = Menu_ItemsMatchingGroup(menu, p);
	for (int i = 0; i < count; ++i)
	{
		itemDef_s *item = Menu_GetMatchingItemByNumber(menu, i, p);
		if (!item)
			continue;
		Window_AddDynamicFlags(contextIndex, &item->window,
		                       WINDOW_VISIBLE | (fadeOut ? WINDOW_FADING_OUT : WINDOW_FADING_IN));
		Window_RemoveDynamicFlags(contextIndex, &item->window, fadeOut ? WINDOW_FADING_IN : WINDOW_FADING_OUT);
	}
}

// 007202D0  ui/ui_shared.cpp:2115 (14041A420)
void Script_Show(LocalClientNum_t, UiContext *dc, itemDef_s *item, const char **args)
{
	char name[1024];
	if (String_Parse(args, name, sizeof(name)))
		Menu_ShowItemByName(dc->contextIndex, item->parent, name, 1);
}

// 00720330  ui/ui_shared.cpp:2126 (14041A4C0)
void Script_Hide(LocalClientNum_t, UiContext *dc, itemDef_s *item, const char **args)
{
	char name[1024];
	if (String_Parse(args, name, sizeof(name)))
		Menu_ShowItemByName(dc->contextIndex, item->parent, name, 0);
}

// 00720390  ui/ui_shared.cpp:2137 (14041A560)
void Script_FadeIn(LocalClientNum_t, UiContext *dc, itemDef_s *item, const char **args)
{
	char name[1024];
	if (String_Parse(args, name, sizeof(name)))
		Menu_FadeItemByName(dc->contextIndex, item->parent, name, 0);
}

// 007203F0  ui/ui_shared.cpp:2148 (14041A610)
void Script_FadeOut(LocalClientNum_t, UiContext *dc, itemDef_s *item, const char **args)
{
	char name[1024];
	if (String_Parse(args, name, sizeof(name)))
		Menu_FadeItemByName(dc->contextIndex, item->parent, name, 1);
}

// 00720450  ui/ui_shared.cpp:2158 (14041A6C0)
void Script_ShowMenu(LocalClientNum_t, UiContext *dc, itemDef_s *, const char **args)
{
	char name[1024];
	if (!String_Parse(args, name, sizeof(name)))
		return;
	if (menuDef_t *menu = Menus_FindByName(dc, name))
		Window_AddDynamicFlags(dc->contextIndex, &menu->window, WINDOW_VISIBLE);
}

// 007204B0  ui/ui_shared.cpp:2167 (14041A710)
void Script_HideMenu(LocalClientNum_t, UiContext *dc, itemDef_s *, const char **args)
{
	char name[1024];
	if (!String_Parse(args, name, sizeof(name)))
		return;
	if (menuDef_t *menu = Menus_FindByName(dc, name))
		Window_RemoveDynamicFlags(dc->contextIndex, &menu->window, WINDOW_VISIBLE);
}

// "self" closes the menu the item is in
static inline void CloseMenu(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args,
                             bool effects)
{
	char name[1024];
	if (!String_Parse(args, name, sizeof(name)))
		return;
	menuDef_t *menu;
	if (!strcmp(name, "self"))
		menu = item->parent;
	else if (!(menu = Menus_FindByName(dc, name)))
		return;
	dc->enableSlideAndFadeEffectForMenu = effects;
	Menus_Close(localClientNum, dc, menu);
}

// 0072D230  ui/ui_shared.cpp:2608 (14041C2F0)
void Script_Close(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	CloseMenu(localClientNum, dc, item, args, true);
}

// 0072D2F0  ui/ui_shared.cpp:2627 (14041C390)
void Script_CloseImmediate(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	CloseMenu(localClientNum, dc, item, args, false);
}

// 00732D30  ui/ui_shared.cpp:2646 (14041C430)
void Script_InGameOpen(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *, const char **args)
{
	char name[1024];
	if (String_Parse(args, name, sizeof(name)) && store_140E61798 == 10)
		Menus_OpenByName(localClientNum, dc, name);
}

// 0072D3B0  ui/ui_shared.cpp:2656 (14041C490)
void Script_InGameClose(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *, const char **args)
{
	char name[1024];
	if (!String_Parse(args, name, sizeof(name)) || store_140E61798 != 10)
		return;
	if (menuDef_t *menu = Menus_FindByName(dc, name))
	{
		dc->enableSlideAndFadeEffectForMenu = true;
		Menus_Close(localClientNum, dc, menu);
	}
}

// 007303C0  ui/ui_shared.cpp:2695 (14041C5F0): a text field starts being edited
void Script_FocusFirstInMenu(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **)
{
	itemDef_s *focus = Menu_FocusFirstSelectableItem(localClientNum, dc, item->parent);
	if (!focus)
		return;
	switch (focus->type)
	{
	case 5: case 7: case 13: case 14: case 30:
		Item_TextField_BeginEdit(localClientNum, dc->contextIndex, focus);
	}
}

// 007211A0  ui/ui_shared.cpp:2855 (14041CF70)
void Script_ResetDvar(LocalClientNum_t, UiContext *, itemDef_s *, const char **args)
{
	char dvarName[1024];
	if (!String_Parse(args, dvarName, sizeof(dvarName)) || !dvarName[0])
		return;
	if (dvar_t *dvar = Dvar_FindMalleableVar(dvarName))
		Dvar_SetVariant(dvar, dvar->reset, DVAR_SOURCE_INTERNAL);
}

// 0072D4D0  ui/ui_shared.cpp:2871 (14041CFD0)
void Script_ExecKeyHandler(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	char val[1024];
	if (String_Parse(args, val, sizeof(val)))
		Menu_CheckOnKey(localClientNum, dc, item->parent, atoi(val));
}

// 007326A0  ui/ui_shared.cpp:2892 (14041D140)
void Script_ExecKeyPress(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	char val[1024];
	if (!String_Parse(args, val, sizeof(val)))
		return;
	Menu_HandleKey(localClientNum, dc, item->parent, atoi(val), 1);
	Menu_HandleKey(localClientNum, dc, item->parent, atoi(val), 0);
}

// 00721620  ui/ui_shared.cpp:3005 (14041D640)
void Script_ExecOnDvarStringValue(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	Script_ConditionalExecHandler(localClientNum, dc, item, args, Script_ExecIfStringsEqual, Script_AddTextWrapper);
}

// 00721650  ui/ui_shared.cpp:3011 (14041D670)
void Script_ExecOnDvarIntValue(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	Script_ConditionalExecHandler(localClientNum, dc, item, args, Script_ExecIfIntsEqual, Script_AddTextWrapper);
}

// 00721680  ui/ui_shared.cpp:3017 (14041D6A0)
void Script_ExecOnDvarFloatValue(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	Script_ConditionalExecHandler(localClientNum, dc, item, args, Script_ExecIfFloatsEqual, Script_AddTextWrapper);
}

// 007216B0  ui/ui_shared.cpp:3023 (14041D6D0)
void Script_ExecNowOnDvarStringValue(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	Script_ConditionalExecHandler(localClientNum, dc, item, args, Script_ExecIfStringsEqual, Cbuf_ExecuteBufferUI);
}

// 007216E0  ui/ui_shared.cpp:3029 (14041D700)
void Script_ExecNowOnDvarIntValue(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	Script_ConditionalExecHandler(localClientNum, dc, item, args, Script_ExecIfIntsEqual, Cbuf_ExecuteBufferUI);
}

// 00721710  ui/ui_shared.cpp:3035 (14041D730)
void Script_ExecNowOnDvarFloatValue(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	Script_ConditionalExecHandler(localClientNum, dc, item, args, Script_ExecIfFloatsEqual, Cbuf_ExecuteBufferUI);
}

// 00721740  ui/ui_shared.cpp:3040 (14041D760)
void Script_RespondOnDvarStringValue(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	Script_ConditionalResponseHandler(localClientNum, dc, item, args, Script_ExecIfStringsEqual);
}

// 00721760  ui/ui_shared.cpp:3046 (14041D780)
void Script_RespondOnDvarIntValue(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	Script_ConditionalResponseHandler(localClientNum, dc, item, args, Script_ExecIfIntsEqual);
}

// 00721780  ui/ui_shared.cpp:3052 (14041D7A0)
void Script_RespondOnDvarFloatValue(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	Script_ConditionalResponseHandler(localClientNum, dc, item, args, Script_ExecIfFloatsEqual);
}

// 00721A10  ui/ui_shared.cpp:3120 (14041DAC0)
void Script_FeederTop(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **)
{
	listBoxDef_s *listPtr = Item_GetListBoxDef(item);
	if (!listPtr)
		return;
	if (listPtr->notselectable)
	{
		listPtr->startPos[dc->contextIndex] = 0;
		return;
	}
	listPtr->cursorPos[dc->contextIndex] = 0;
	listPtr->startPos[dc->contextIndex] = 0;
	UI_FeederSelection(localClientNum, dc->contextIndex, listPtr->special, 0);
}

// 00728270  ui/ui_shared.cpp:4118 (14041E770)
void Item_RunEventScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char *eventName)
{
	for (GenericEventHandler *event = item->onEvent; event; event = event->next)
	{
		if (I_stricmp(event->name, eventName))
			continue;
		Item_RunSingleEventScript(localClientNum, dc, item, event->eventScript);
		return;
	}
}
#endif
