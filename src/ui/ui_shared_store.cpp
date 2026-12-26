// ui/ui_shared.cpp, Store build: the commands of a menu's event scripts. The table at 140901520, rows of {command,
// handler}, names them. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include <ctype.h>
#include <math.h>
#include <cstdlib>
#include <cstring>

#include "client/client.h"
#include "gfx_d3d/r_store_local.h"
#include "qcommon/threads.h"
#include "t6_static.h"
#include "ui/ui_shared.h"
#include "ui/ui_register_dvars.h"
#include "win32/win_shared.h"
#include "universal/com_expressions.h"
#include "universal/com_memory.h"
#include "universal/dvar.h"
#include "universal/q_parse_store.h"
#include "universal/q_shared.h"

extern int store_140E61798;  // 10: in a game (CL_LocalClientIsInGame's test, inline here)

typedef void (*TextCallback)(LocalClientNum_t, ControllerIndex_t, itemDef_s *, const char *);
typedef bool (*StringCompare)(const char *, const char *);

extern "C" uiInfo_s store_uiRefresh_info;  // the one uiInfo_s (UI_GetInfo, inline here)
extern const dvar_t *ui_gametype;
extern "C" unsigned int store_143ED8224;       // qcommon/com_gamemodes.cpp's sGameModeState
extern "C" unsigned int store_sessionModeFlags;  // qcommon/com_sessionmodes.cpp's sSessionModeState
extern "C" bool store_141EF8675;               // com_sessionmodes.cpp's bInBackupState
extern bool store_141EF8674;                   // com_gamemodes.cpp's bInBackupState
extern const dvar_t *loc_warnings;
extern const dvar_t *loc_warningsAsErrors;
extern int g_editingField;
extern itemDef_s *g_editItem;

const char *SE_GetString_FastFile(const char *psPackageAndStringReference);
bool EvaluateExpression(LocalClientNum_t localClientNum, itemDef_s *item, ExpressionStatement *statement, Operand *result);
void Com_SessionMode_ResetModes();
void Com_GametypeSettings_SetGametype(const char *gametype, bool loadDefaultSettings, bool force);
void sub_1404071C0(LocalClientNum_t localClientNum, int menu);  // ui_mp/ui_main_mp.cpp's UI_SetActiveMenu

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

// ---- what the handlers above and the commands below use ----------------------------------------------------------

static inline const char *Dvar_GetVariantStringInline(const dvar_t *dvar)  // name made up: Dvar_GetVariantString
{
	return dvar ? Dvar_ValueToString(dvar, dvar->current) : "";
}
// 00774BD0  universal/dvar.cpp (inlined)
static inline const char *Dvar_GetStringInline(const dvar_t *dvar)  // name made up: Dvar_GetString
{
	if (!dvar)
		return "";
	if (dvar->type != DVAR_TYPE_ENUM)
		return dvar->current.string;
	return dvar->domain.enumeration.stringCount ? dvar->domain.enumeration.strings[dvar->current.integer] : "";
}

// Both open commands accept a literal menu or the value of a named dvar.
template <int (*Open)(LocalClientNum_t, UiContext *, const char *)>
static void Script_OpenParsedMenu(LocalClientNum_t localClientNum, UiContext *dc, const char **args)
{
	char name[1024], searchValue[1024];
	if (!String_Parse(args, name, sizeof(name)))
		return;
	if (I_stricmp(name, "dvarstring"))
	{
		Open(localClientNum, dc, name);
		return;
	}
	// B1337: an unterminated run of quotes or '(' can leave name unchanged on parse failure.
	do
	{
		String_Parse(args, name, sizeof(name));
	} while (!I_stricmp(name, "(") || !I_stricmp(name, "\""));
	I_strncpyz(searchValue, Dvar_GetStringInline(Dvar_FindVar(name)), sizeof(searchValue));
	while (!I_stricmp(name, "(") || !I_stricmp(name, "\""))
		String_Parse(args, name, sizeof(name));
	Open(localClientNum, dc, searchValue);
}

// 00732AB0  ui/ui_shared.cpp:2176 (14041A760)
void Script_Open(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *, const char **args)
{
	Script_OpenParsedMenu<Menus_OpenByName>(localClientNum, dc, args);
}

// 00732BF0  ui/ui_shared.cpp:2209 (14041AA40)
void Script_OpenImmediate(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *, const char **args)
{
	Script_OpenParsedMenu<Menus_OpenImmediateByName>(localClientNum, dc, args);
}

// 00720510  ui/ui_shared.cpp:2365 (14041B080)
void Script_OpParse(int *value, const char **args)
{
	char op[1024], arg[1024];
	// B1338: on parse failure arg can still be uninitialized or hold a previous token.
	String_Parse(args, arg, sizeof(arg));
	I_strncpyz(op, arg, sizeof(op));
	const bool add = !I_stricmp(op, "+");
	if (add || !I_stricmp(op, "-"))
	{
		String_Parse(args, arg, sizeof(arg));
		const unsigned operand = atoi(arg);
		*value = (int)(add ? *value + operand : *value - operand);
		String_Parse(args, arg, sizeof(arg));
	}
}

static inline bool Item_IsTextField(const itemDef_s *item)
{
	switch (item->type)
	{
	case 5: case 7: case 13: case 14: case 30:
		return true;
	default:
		return false;
	}
}

// qcommon/cmd.h (inlined): the item whose script runs the command
static inline itemDef_s *Cmd_ItemDef()
{
	const CmdArgs *args = static_cast<const CmdArgs *>(Sys_GetValue(4));
	return args->itemDef[args->nesting];
}

// 0071E100's sibling, ui/ui_shared.cpp (inlined): four numbers
static inline int Color_Parse(const char **p, vec4_t *c)
{
	for (float &value : c->v)
	{
		const char *token = Com_ParseOnLine(p);
		if (!token || !token[0])
			return 0;
		value = static_cast<float>(atof(token));
	}
	return 1;
}

// 0071EF00  ui/ui_shared.cpp:977 (140418330): items of that name or group; what is before an asterisk is enough then
int Menu_ItemsMatchingGroup(menuDef_t *menu, const char *name)
{
	int count = 0;
	int wildcard = -1;
	if (const char *p = strstr(name, "*"))
		wildcard = static_cast<int>(p - name);
	for (int i = 0; i < menu->itemCount; ++i)
	{
		const windowDef_t &window = menu->items[i]->window;
		if (wildcard == -1)
		{
			if ((window.name && !I_stricmp(window.name, name)) || (window.group && !I_stricmp(window.group, name)))
				++count;
		}
		else if ((window.name && !I_strncmp(window.name, name, wildcard)) ||
		         (window.group && !I_strncmp(window.group, name, wildcard)))
			++count;
	}
	return count;
}

// 0071F270  ui/ui_shared.cpp:1112 (140418960)
itemDef_s *Menu_FindItemByName(menuDef_t *menu, const char *p)
{
	if (!menu || !p)
		return nullptr;
	for (int i = 0; i < menu->itemCount; ++i)
		if (menu->items[i]->window.name && !I_stricmp(p, menu->items[i]->window.name))
			return menu->items[i];
	return nullptr;
}

// 0071F2E0  ui/ui_shared.cpp:1133 (1404189F0): the first of that name that is visible and no decoration, else the last
// of that name
itemDef_s *Menu_FindFirstFocusableItemByName(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu,
                                             const char *p)
{
	if (!menu || !p)
		return nullptr;
	int found = -1;
	for (int i = 0; i < menu->itemCount; ++i)
	{
		itemDef_s *item = menu->items[i];
		if (!item->window.name || I_stricmp(p, item->window.name))
			continue;
		if (Item_IsVisible(localClientNum, dc->contextIndex, item) && !(item->window.staticFlags & WINDOW_DECORATION))
			return item;
		found = i;
	}
	return found >= 0 ? menu->items[found] : nullptr;
}

// 0071F390  ui/ui_shared.cpp:1163 (140418AE0)
animParamsDef_t *Item_FindStateByName(itemDef_s *item, const char *p)
{
	if (!item || !p || !item->animInfo)
		return nullptr;
	for (int i = 0; i < item->animInfo->animStateCount; ++i)
	{
		animParamsDef_t *state = item->animInfo->animStates[i];
		if (state->name && !I_stricmp(p, state->name))
			return state;
	}
	return nullptr;
}

// 0072BDB0  ui/ui_shared.cpp:1335 (1404194C0): "*" for all of the menu's items
void UI_AnimateItemInternal(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu, const char *itemName,
                            const char *newStateName, int milliseconds, bool reverse)
{
	if (!menu)
		return;
	for (int i = 0; i < menu->itemCount; ++i)
	{
		if (itemName[0] != '*' &&
		    (!menu->items[i]->window.name || I_stricmp(itemName, menu->items[i]->window.name)))
			continue;
		itemDef_s *item = menu->items[i];
		if (animParamsDef_t *state = Item_FindStateByName(item, newStateName))
			Item_AnimateToState(localClientNum, dc, item, state, milliseconds, reverse);
	}
}

// 0071FAB0  ui/ui_shared.cpp:1410 (140419860)
void Script_SetItemColor(LocalClientNum_t, UiContext *dc, itemDef_s *item, const char **args)
{
	char itemname[1024], name[1024];
	if (!String_Parse(args, itemname, sizeof(itemname)) || !String_Parse(args, name, sizeof(name)))
		return;
	const int count = Menu_ItemsMatchingGroup(item->parent, itemname);
	vec4_t color;
	if (!Color_Parse(args, &color))
		return;
	for (int i = 0; i < count; ++i)
		if (itemDef_s *match = Menu_GetMatchingItemByNumber(item->parent, i, itemname))
			Item_SetColor(dc->contextIndex, match, name, color);
}

// 0071FE60  ui/ui_shared.cpp:1557 (140419A30)
int Menus_FindIndexByHash(const UiContext *dc, unsigned int hash)
{
	if (dc->menuCount == 0)
		return -1;
	int low = 0, high = dc->menuCount - 1;
	do
	{
		const int middle = (high - low) / 2 + low;
		if (dc->Menus[middle].hash == hash)
			return middle;
		if (dc->Menus[middle].hash < hash)
			low = middle + 1;
		else
			high = middle - 1;
	} while (low <= high);
	return -1;
}

// 0071FEF0  ui/ui_shared.cpp:1587 (inlined): the last four found are looked at first
static inline menuDef_t *Menus_FindByHash(UiContext *dc, unsigned int hash)
{
	unsigned int pos = dc->historyPos;
	for (int count = dc->historyCount; count; --count)
	{
		if (dc->history[pos].hash == hash)
			return dc->history[pos].menu;
		pos = (pos - 1) & 3;
	}
	const int index = Menus_FindIndexByHash(dc, hash);
	if (index < 0)
		return nullptr;
	dc->historyPos = (dc->historyPos + 1) & 3;
	dc->history[dc->historyPos] = dc->Menus[index];
	++dc->historyCount;
	if (dc->historyCount > 4)
		dc->historyCount = 4;
	return dc->Menus[index].menu;
}

// 0071FFD0  ui/ui_shared.cpp:1616 (140419AC0)
menuDef_t *Menus_FindByName(const UiContext *dc, const char *p)
{
	unsigned int hash = 0;
	if (p)
	{
		hash = 5381;
		for (; *p; ++p)
			hash = hash * 33 + tolower(*p);
	}
	return Menus_FindByHash(const_cast<UiContext *>(dc), hash);
}

// 0072CEB0  ui/ui_shared.cpp:2243 (14041AD20): the blur goes with the last one
bool RemoveMenuFromBlurStack(LocalClientNum_t localClientNum, UiContext *dc, const char *menuName)
{
	if (dc->blurMenuStackIndex < 0 || !menuName || !menuName[0] ||
	    static_cast<unsigned int>(strlen(menuName)) >= sizeof(BlurStackEntry))
		return false;
	for (int i = 0; i <= dc->blurMenuStackIndex; ++i)
	{
		if (I_strnicmp(dc->blurMenuStack[i].menuName, menuName, sizeof(BlurStackEntry)))
			continue;
		for (; i < dc->blurMenuStackIndex; ++i)
			I_strncpyz(dc->blurMenuStack[i].menuName, dc->blurMenuStack[i + 1].menuName, sizeof(BlurStackEntry));
		if (--dc->blurMenuStackIndex < 0)
			UI_AnimateItemInternal(localClientNum, dc, dc->uiBlurMenu, "BlurItem", "FadeOut", 180, false);
		return true;
	}
	return false;
}

// 0072CFD0  ui/ui_shared.cpp:2280 (14041AF10): not in a game
void Script_ActivateBlur(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **)
{
	const char *menuName = item->parent->window.name;
	for (const clientUIActive_t &client : clientUIActives)  // CL_AnyLocalClientStateActive, inline
		if ((client.flags & 1) && client.connectionState == CA_ACTIVE)
			return;
	if (!menuName || !menuName[0] || static_cast<unsigned int>(strlen(menuName)) >= sizeof(BlurStackEntry))
		return;
	RemoveMenuFromBlurStack(localClientNum, dc, menuName);
	if (dc->blurMenuStackIndex >= 7)
		return;
	++dc->blurMenuStackIndex;
	I_strncpyz(dc->blurMenuStack[dc->blurMenuStackIndex].menuName, menuName, sizeof(BlurStackEntry));
	UI_AnimateItemInternal(localClientNum, dc, dc->uiBlurMenu, "BlurItem", "FadeIn", 180, false);
}

// 007302D0  ui/ui_shared.cpp:2667 (14041C500)
itemDef_s *Menu_FocusFirstSelectableItem(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu)
{
	if (Menu_HandleMouseMove(localClientNum, dc, menu))
		return menu->items[menu->cursorItem[dc->contextIndex]];
	menu->cursorItem[dc->contextIndex] = 0;
	for (int i = 0; i < menu->itemCount;)
	{
		if (Item_SetFocus(localClientNum, dc, menu->items[i], dc->cursor.x, dc->cursor.y))
			return menu->items[i];
		++i;
		menu->cursorItem[dc->contextIndex] = i;
	}
	menu->cursorItem[dc->contextIndex] = 0;
	return nullptr;
}

// 00730470  ui/ui_shared.cpp:2712 (14041C650)
void Script_SetFocus(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	T6_STATIC bool printOnce T6_AT("Script_SetFocus", "printOnce");
	char name[1024];
	if (!String_Parse(args, name, sizeof(name)))
		return;
	itemDef_s *focus = Menu_FindFirstFocusableItemByName(localClientNum, dc, item->parent, name);
	if (!focus)
		return;
	if (!Item_SetFocus(localClientNum, dc, focus, focus->window.rect.x, focus->window.rect.y))
	{
		if (printOnce)
			printOnce = false;
		return;
	}
	if (Item_IsTextField(focus))
		Item_TextField_BeginEdit(localClientNum, dc->contextIndex, focus);
}

// 007305C0  ui/ui_shared.cpp:2745 (14041C710): the first item that the dvar's value lets have the focus
void Script_SetFocusByDvar(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	char dvarName[1024];
	if (!String_Parse(args, dvarName, sizeof(dvarName)))
		return;
	menuDef_t *parent = item->parent;
	for (int i = 0; i < parent->itemCount; ++i)
	{
		itemDef_s *focus = parent->items[i];
		if (!focus->typeData.data || !(focus->dvarFlags & 0x10))
			continue;
		if (!focus->dvarTest)
			Com_Error(ERR_DROP, "\x15Script_SetFocusByDvar: Item's dvarTest field is empty.");
		if (I_stricmp(focus->dvarTest, dvarName) || !Item_EnableShowViaDvar(focus, 0x10))
			continue;
		if (!Item_SetFocus(localClientNum, dc, focus, focus->window.rect.x, focus->window.rect.y))
			Menu_FocusFirstSelectableItem(localClientNum, dc, item->parent);
		return;
	}
}

// 0072D430  ui/ui_shared.cpp:2786 (14041C8E0)
void Script_ChangeState(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **args)
{
	char newStateName[1024], milliSecondsString[1024];
	if (!String_Parse(args, newStateName, sizeof(newStateName)) ||
	    !String_Parse(args, milliSecondsString, sizeof(milliSecondsString)))
		return;
	const int milliseconds = atoi(milliSecondsString);
	if (animParamsDef_t *state = Item_FindStateByName(item, newStateName))
		Item_AnimateToState(localClientNum, dc, item, state, milliseconds, false);
}

// 00721370  ui/ui_shared.cpp:2926 (14041D290)
void Script_ConditionalExecHandler(LocalClientNum_t localClientNum, UiContext *, itemDef_s *item, const char **args,
                                   StringCompare compare, TextCallback textCallback)
{
	char dvarName[1024], testValue[1024], command[1024];
	if (!String_Parse(args, dvarName, sizeof(dvarName)) || !String_Parse(args, testValue, sizeof(testValue)) ||
	    !Command_Parse(args, command, sizeof(command) - 1))
		return;
	if (!compare(Dvar_GetVariantStringInline(Dvar_FindVar(dvarName)), testValue))
		return;
	const ControllerIndex_t controllerIndex = Com_LocalClient_GetControllerIndex(localClientNum);
	I_strncat(command, sizeof(command), "\n");
	textCallback(localClientNum, controllerIndex, item, command);
}

// 00721480  ui/ui_shared.cpp:2949 (14041D430): the menu's number is its place among the config strings from 2058
void Script_ConditionalResponseHandler(LocalClientNum_t localClientNum, UiContext *, itemDef_s *item,
                                       const char **args, StringCompare compare)
{
	char dvarName[1024], testValue[1024], command[1024];
	if (!String_Parse(args, dvarName, sizeof(dvarName)) || !String_Parse(args, testValue, sizeof(testValue)) ||
	    !String_Parse(args, command, sizeof(command)))
		return;
	if (!compare(Dvar_GetVariantStringInline(Dvar_FindVar(dvarName)), testValue))
		return;
	int menuIndex;
	for (menuIndex = 0; menuIndex < 32; ++menuIndex)
	{
		// CL_GetConfigString, inline
		const char *menuName = cls.gameState.stringData + cls.gameState.stringOffsets[menuIndex + 0x80A];
		if (menuName[0] && !I_stricmp(item->parent->window.name, menuName))
			break;
	}
	if (menuIndex == 32)
		menuIndex = -1;
	Cbuf_AddText(localClientNum, va("cmd mr %i %i %s\n", cls.serverId, menuIndex, command));
}

// 00721590  ui/ui_shared.cpp:2987 (14041D5A0)
bool Script_ExecIfStringsEqual(const char *dvarValue, const char *testValue)
{
	return I_stricmp(dvarValue, testValue) == 0;
}

// 007215B0  ui/ui_shared.cpp:2993 (14041D5C0)
bool Script_ExecIfIntsEqual(const char *dvarValue, const char *testValue)
{
	return atoi(dvarValue) == atoi(testValue);
}

// 007215E0  ui/ui_shared.cpp:2999 (14041D5F0)
bool Script_ExecIfFloatsEqual(const char *dvarValue, const char *testValue)
{
	return fabsf(static_cast<float>(atof(dvarValue) - atof(testValue))) < 0.00001f;
}

// name made up (14041D7C0): in the server a part of each Script_SetLocalVar
const UILocalVar *Script_ParseLocalVar(UiContext *dc, const char **args)
{
	char name[256];
	return String_Parse(args, name, sizeof(name)) ? UILocalVar_FindOrCreate(&dc->localVars, name) : nullptr;
}

// ui_localvars.cpp (inlined)
static inline void UILocalVar_SetInt(const UILocalVar *var, int i)
{
	UILocalVar *v = const_cast<UILocalVar *>(var);
	if (v->type == UILOCALVAR_STRING)
		FreeString(v->u.string);
	v->type = UILOCALVAR_INT;
	v->u.integer = i;
}
static inline void UILocalVar_SetBool(const UILocalVar *var, bool b)
{
	UILocalVar_SetInt(var, b);
}
static inline void UILocalVar_SetFloat(const UILocalVar *var, float f)
{
	UILocalVar *v = const_cast<UILocalVar *>(var);
	if (v->type == UILOCALVAR_STRING)
		FreeString(v->u.string);
	v->type = UILOCALVAR_FLOAT;
	v->u.value = f;
}

// 007217A0  ui/ui_shared.cpp:3068 (14041D890)
void Script_SetLocalVarBool(LocalClientNum_t, UiContext *dc, itemDef_s *, const char **args)
{
	const UILocalVar *var = Script_ParseLocalVar(dc, args);
	char string[256];
	if (String_Parse(args, string, sizeof(string)) && var)
		UILocalVar_SetBool(var, atoi(string) != 0);
}

// 00721840  ui/ui_shared.cpp:3081 (14041D910)
void Script_SetLocalVarInt(LocalClientNum_t, UiContext *dc, itemDef_s *, const char **args)
{
	const UILocalVar *var = Script_ParseLocalVar(dc, args);
	char string[256];
	if (String_Parse(args, string, sizeof(string)) && var)
		UILocalVar_SetInt(var, atoi(string));
}

// 007218E0  ui/ui_shared.cpp:3094 (14041D980)
void Script_SetLocalVarFloat(LocalClientNum_t, UiContext *dc, itemDef_s *, const char **args)
{
	const UILocalVar *var = Script_ParseLocalVar(dc, args);
	char string[256];
	if (String_Parse(args, string, sizeof(string)) && var)
		UILocalVar_SetFloat(var, static_cast<float>(atof(string)));
}

// 00721980  ui/ui_shared.cpp:3107 (14041DA10)
void Script_SetLocalVarString(LocalClientNum_t, UiContext *dc, itemDef_s *, const char **args)
{
	const UILocalVar *var = Script_ParseLocalVar(dc, args);
	char string[256];
	if (String_Parse(args, string, sizeof(string)) && var)
		UILocalVar_SetString(var, string);
}

// 0072D540  ui/ui_shared.cpp:3142 (14041DB20)
void Script_FeederBottom(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **)
{
	listBoxDef_s *listPtr = Item_GetListBoxDef(item);
	if (!listPtr)
		return;
	const UIContextIndex_t contextIndex = dc->contextIndex;
	const int count = UI_FeederCount(localClientNum, contextIndex, listPtr->special, listPtr);
	const int first = count - Item_ListBox_Viewmax(localClientNum, contextIndex, item);
	const int startPos = first > 0 ? first : 0;
	if (listPtr->notselectable)
	{
		listPtr->startPos[contextIndex] = startPos;
		return;
	}
	const int viewmax = Item_ListBox_Viewmax(localClientNum, contextIndex, item);
	const int last = UI_FeederCount(localClientNum, contextIndex, listPtr->special, listPtr) - 1;
	Item_ListBox_SetCursorPos(localClientNum, contextIndex, item, startPos, viewmax, last > 0 ? last : 0);
}

// qcommon/com_sessionmodes.cpp (inlined)
static inline void Com_SessionMode_SetMode(int mode, bool enable)
{
	if (store_141EF8675)
		Com_Error(ERR_FATAL, "\x15" "Com_GameMode_SetMode: Can not set the mode when in backup block!");
	if (enable)
		store_sessionModeFlags |= 1u << mode;
	else
		store_sessionModeFlags &= ~(1u << mode);
}
static inline void SetSessionMode(int mode, const char **args)
{
	char valString[1024];
	if (String_Parse(args, valString, sizeof(valString)))
		Com_SessionMode_SetMode(mode, atoi(valString) != 0);
}

// 00721A70  ui/ui_shared.cpp:3599 (14041DFD0)
void Script_SessionMode_SetOnlineGame(LocalClientNum_t, UiContext *, itemDef_s *, const char **args)
{
	SetSessionMode(SESSIONMODE_ONLINE, args);
}

// 00721AD0  ui/ui_shared.cpp:3611 (14041E050)
void Script_SessionMode_SetSystemLink(LocalClientNum_t, UiContext *, itemDef_s *, const char **args)
{
	SetSessionMode(SESSIONMODE_SYSTEMLINK, args);
}

// 00721B30  ui/ui_shared.cpp:3623 (14041E0D0)
void Script_SessionMode_SetPrivate(LocalClientNum_t, UiContext *, itemDef_s *, const char **args)
{
	SetSessionMode(SESSIONMODE_PRIVATE, args);
}

// 00721B90  ui/ui_shared.cpp:3635 (14041E150)
void Script_GameMode_SetMode(LocalClientNum_t, UiContext *, itemDef_s *, const char **args)
{
	char modeString[1024], valString[1024];
	if (!String_Parse(args, modeString, sizeof(modeString)) || !String_Parse(args, valString, sizeof(valString)))
		return;
	const bool enable = atoi(valString) != 0;
	const unsigned int mode = atoi(modeString);
	if (mode >= 9)
		return;
	// Com_GameMode_SetMode, inline
	if (store_141EF8674)
		Com_Error(ERR_FATAL, "\x15" "Com_GameMode_SetMode: Can not set the mode when in backup block!");
	if (enable)
		store_143ED8224 |= 1u << mode;
	else
		store_143ED8224 &= ~(1u << mode);
}

// 00721C50  ui/ui_shared.cpp:3657 (14041E200)
void Script_GameMode_ResetModes(LocalClientNum_t, UiContext *, itemDef_s *, const char **)
{
	// Com_GameMode_ResetModes, inline
	if (store_141EF8674)
		Com_Error(ERR_FATAL, "\x15" "Com_GameMode_ResetModes: Can not reset the modes when in backup block!");
	store_143ED8224 = 0;
}

// 00721C60  ui/ui_shared.cpp:3663 (14041E230)
void Script_SessionMode_ResetModes(LocalClientNum_t, UiContext *, itemDef_s *, const char **)
{
	Com_SessionMode_ResetModes();
}

// 00728050  ui/ui_shared.cpp:3846 (14041E4F0): bit 64 is let through and changes bit 0 (an original bug; in the server
// it changes none)
void Script_SetUIVisibilityBit(LocalClientNum_t localClientNum, UiContext *, itemDef_s *, const char **args)
{
	char bitShiftString[4], valueString[128];
	if (!String_Parse(args, bitShiftString, sizeof(bitShiftString)) ||
	    !String_Parse(args, valueString, sizeof(valueString)))
		return;
	const unsigned int bitShift = atoi(bitShiftString);
	const int value = atoi(valueString);
	if (bitShift > 64)
		return;
	const unsigned long long bit = 1ull << (bitShift & 63);
	if (value)
		store_uiVisibility.localVisibilityBits[localClientNum] |= bit;
	else
		store_uiVisibility.localVisibilityBits[localClientNum] &= ~bit;
}

// ---- console commands: the exe registers them from 140420580 on ----------------------------------------------------

// 00722060  ui/ui_shared.cpp:4214 (14041EB00): setlocalvarbool
void UI_SetLocalVarBool_f()
{
	if (const UILocalVar *var = UILocalVar_FindOrCreate(&store_uiRefresh_info.uiDC.localVars, Cmd_Argv(1)))
		UILocalVar_SetBool(var, atoi(Cmd_Argv(2)) != 0);
}

// 007220B0  ui/ui_shared.cpp:4226 (14041EBD0): setlocalvarint
void UI_SetLocalVarInt_f()
{
	if (const UILocalVar *var = UILocalVar_FindOrCreate(&store_uiRefresh_info.uiDC.localVars, Cmd_Argv(1)))
		UILocalVar_SetInt(var, atoi(Cmd_Argv(2)));
}

// 007220F0  ui/ui_shared.cpp:4238 (14041EC90): setlocalvarfloat
void UI_SetLocalVarFloat_f()
{
	if (const UILocalVar *var = UILocalVar_FindOrCreate(&store_uiRefresh_info.uiDC.localVars, Cmd_Argv(1)))
		UILocalVar_SetFloat(var, static_cast<float>(atof(Cmd_Argv(2))));
}

// 00722140  ui/ui_shared.cpp:4250 (14041ED70): setlocalvarstring
void UI_SetLocalVarString_f()
{
	if (const UILocalVar *var = UILocalVar_FindOrCreate(&store_uiRefresh_info.uiDC.localVars, Cmd_Argv(1)))
		UILocalVar_SetString(var, Cmd_Argv(2));
}

// 00722350  ui/ui_shared.cpp:4337 (14041F0E0): showmenu
void UI_ShowMenu_f()
{
	UiContext *dc = &store_uiRefresh_info.uiDC;
	if (Cmd_Argc() != 2)
		return;
	if (menuDef_t *menu = Menus_FindByName(dc, Cmd_Argv(1)))
		Window_AddDynamicFlags(dc->contextIndex, &menu->window, WINDOW_VISIBLE);
}

// 00722380  ui/ui_shared.cpp:4347 (14041F140): hidemenu
void UI_HideMenu_f()
{
	UiContext *dc = &store_uiRefresh_info.uiDC;
	if (Cmd_Argc() != 2)
		return;
	if (menuDef_t *menu = Menus_FindByName(dc, Cmd_Argv(1)))
		Window_RemoveDynamicFlags(dc->contextIndex, &menu->window, WINDOW_VISIBLE);
}

// 0072D6A0  ui/ui_shared.cpp:4382 (14041F2E0): closemenuimmediate
void UI_CloseMenuImmediate_f()
{
	UiContext *dc = &store_uiRefresh_info.uiDC;
	menuDef_t *menu = Menus_FindByName(dc, Cmd_Argv(1));
	if (!menu)
		return;
	dc->enableSlideAndFadeEffectForMenu = false;
	Menus_Close(LOCAL_CLIENT_0, dc, menu);
}

// 00730720  ui/ui_shared.cpp:4494 (14041F780): focusitem, the item whose script runs it, or the one of that name in its
// menu
void UI_FocusItem_f()
{
	T6_STATIC bool printOnceFocusItem T6_AT("UI_FocusItem_f", "printOnce");
	itemDef_s *item = Cmd_ItemDef();
	if (!item)
		return;
	const UIContextIndex_t contextIndex = Com_LocalClient_GetUIContextIndex(LOCAL_CLIENT_0);
	UiContext *dc = &store_uiRefresh_info.uiDC;
	if (Cmd_Argc() > 1)
	{
		item = Menu_FindFirstFocusableItemByName(LOCAL_CLIENT_0, dc, item->parent, Cmd_Argv(1));
		if (!item)
			return;
	}
	if (!Item_SetFocus(LOCAL_CLIENT_0, dc, item, item->window.rect.x, item->window.rect.y))
	{
		if (printOnceFocusItem)
			printOnceFocusItem = false;
		return;
	}
	if (Item_IsTextField(item))
		Item_TextField_BeginEdit(LOCAL_CLIENT_0, contextIndex, item);
}

// 00728310  ui/ui_shared.cpp:4725 (14041FF20): refreshFeederSelection
void UI_RefreshFeederSelection_f()
{
	itemDef_s *item = Cmd_ItemDef();
	if (Cmd_Argc() > 1)
		item = Menu_FindItemByName(Menu_GetFocused(&store_uiRefresh_info.uiDC), Cmd_Argv(1));
	if (!item)
		return;
	listBoxDef_s *listPtr = Item_GetListBoxDef(item);
	if (!listPtr)
		return;
	const UIContextIndex_t contextIndex = Com_LocalClient_GetUIContextIndex(LOCAL_CLIENT_0);
	const int count = UI_FeederCount(LOCAL_CLIENT_0, contextIndex, listPtr->special, listPtr);
	int index = listPtr->cursorPos[contextIndex];
	if (index < 0 || index >= count)
		index = 0;
	UI_FeederSelection(LOCAL_CLIENT_0, contextIndex, listPtr->special, index);
}

// 00722960  ui/ui_shared.cpp:4774 (1404201E0): validatePrivateMatchGametype, the first game type if ui_gametype's is
// none of them
void UI_ValidatePrivateMatchGametype_f()
{
	for (int i = 0; i < sharedUiInfo.numCustomMatchGameTypes; ++i)
		if (!I_strcmp(Dvar_GetStringInline(ui_gametype), sharedUiInfo.customMatchGameTypes[i].gameType))
			return;
	Com_GametypeSettings_SetGametype(sharedUiInfo.customMatchGameTypes[0].gameType, true, false);
}

// 007229B0  ui/ui_shared.cpp:4784 (1404202E0): setactivemenu
void UI_SetActiveMenu_f()
{
	if (Cmd_Argc() != 2)
		return;
	const char *menuType = Cmd_Argv(1);
	if (!I_stricmp(menuType, "theater"))
		sub_1404071C0(LOCAL_CLIENT_0, 0x15);
	else if (!I_stricmp(menuType, "private"))
		sub_1404071C0(LOCAL_CLIENT_0, 0x12);
}

// ---- items and menus ----------------------------------------------------------------------------------------------

// 00723930  ui/ui_shared.cpp:6207 (140423140): the item's dvar's value as an index into the strings of the enum dvar; 0
// for one that isn't there
int Item_DvarEnum_EnumIndex(itemDef_s *item)
{
	const enumDvarDef_s *enumDvar =
	    item->dataType == 11 ? item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.enumDvar : nullptr;
	const dvar_t *dvar = Dvar_FindVar(enumDvar->enumDvarName);
	if (!dvar || dvar->type != DVAR_TYPE_ENUM)
		return 0;
	const int enumStringCount = dvar->domain.enumeration.stringCount;
	const char *value = Dvar_GetVariantStringInline(Dvar_FindVar(item->dvar));
	if (isdigit(value[0]))
	{
		const int index = atoi(value);
		if (index >= 0 && index < enumStringCount)
			return index;
	}
	for (int i = 0; i < enumStringCount; ++i)
		if (!I_stricmp(value, dvar->domain.enumeration.strings[i]))
			return i;
	return 0;
}

// 00724010  ui/ui_shared.cpp:6416 (140423AA0): the cursor goes to the end of the dvar's text. For an item without an
// edit field the address written is the context's number (an original bug, as in the server).
void Item_TextField_BeginEdit(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item)
{
	editFieldDef_s *editPtr = Item_GetEditFieldDef(item);
	if (editPtr)
		editPtr->paintOffset = 0;
	const dvar_t *dvar = Dvar_FindVar(item->dvar);
	editPtr->cursorPos[contextIndex] =
	    item->dvar ? static_cast<int>(strlen(Dvar_GetVariantStringInline(dvar))) : 0;
	g_editingField = 1;
	g_editItem = item;
	playerKeys[localClientNum].overstrikeMode = 1;
	menuDef_t *menu = item->parent;
	for (int i = 0; i < menu->itemCount; ++i)
	{
		if (menu->items[i] != item)
			continue;
		menu->cursorItem[contextIndex] = i;
		return;
	}
}

// 00732950  ui/ui_shared.cpp:7320 (140425D90)
int Menus_OpenByName(LocalClientNum_t localClientNum, UiContext *dc, const char *p)
{
	T6_STATIC char lastMenu[1024] T6_AT("Menus_OpenByName", "lastMenu");
	if (menuDef_t *menu = Menus_FindByName(dc, p))
	{
		dc->enableSlideAndFadeEffectForMenu = true;
		Menus_Open(localClientNum, dc, menu);
		return 1;
	}
	if (strcmp(lastMenu, p))
		strcpy(lastMenu, p);  // the server says once that it isn't there
	return 0;
}

// 007245D0  ui/ui_shared.cpp:7486 (1404262E0): the text's own, moved up by its height, or the item's
rectDef_s *Item_CorrectedTextRect(UIContextIndex_t contextIndex, itemDef_s *item)
{
	T6_STATIC rectDef_s rect T6_AT("Item_CorrectedTextRect", "rect");
	rect = {};
	if (Item_IsTextDefType(item))
	{
		// B1326: an item with a text type must have text data. UCOMISS/JE skips the adjustment for NaN too.
		rect = item->typeData.textDef->textRect[contextIndex];
		if (rect.w < 0.0f || rect.w > 0.0f)
			rect.y -= rect.h;
	}
	else
		rect = item->window.rect;
	return &rect;
}

// 0072FEC0  ui/ui_shared.cpp:11524 (1404304A0): a popup with the focus gets it alone, otherwise the menus from the top
// one down to one that is full screen
int Display_MouseMove(LocalClientNum_t localClientNum, UiContext *dc)
{
	menuDef_t *menu = Menu_GetFocused(dc);
	if (menu && (menu->window.staticFlags & WINDOW_POPUP))
	{
		Menu_HandleMouseMove(localClientNum, dc, menu);
		return 1;
	}
	for (int i = dc->openMenuCount - 1; i >= 0; --i)
	{
		menu = dc->menuStack[i].menu;
		if (Menu_HandleMouseMove(localClientNum, dc, menu) || menu->fullScreen)
			return 1;
	}
	return 1;
}

// ---- strings and scripts ------------------------------------------------------------------------------------------

// The Store reads a bool dvar inline: a bool dvar's byte, else its string as a number (name made up).
static inline bool StoreDvarBool(const dvar_t *dvar)
{
	if (!dvar)
		return false;
	return dvar->type == DVAR_TYPE_BOOL ? dvar->current.enabled : atoi(dvar->current.string) != 0;
}

// 007030E0  stringed/stringed_hooks.cpp:439 (inlined)
static inline const char *SEH_StringEd_GetString(const char *pszReference)
{
	if (!pszReference[0] || !pszReference[1] || pszReference[0] == '^')
		return pszReference;
	return SE_GetString_FastFile(pszReference);
}

// 0071E100  ui/ui_shared.cpp:450 (140417170): the next token of the line, or the text it names after an at sign
int String_Parse(const char **p, char *out, int len)
{
	const char *token = Com_ParseOnLine(p);
	if (!*p)
		return 0;
	if (token[0] == '@')
	{
		if (const char *translated = SEH_StringEd_GetString(token + 1))
		{
			I_strncpyz(out, translated, len);
			return 1;
		}
		if (StoreDvarBool(loc_warnings) && StoreDvarBool(loc_warningsAsErrors))
			Com_Error(ERR_LOCALIZATION, "Could not translate menu string reference %s", token);
	}
	I_strncpyz(out, token, len);
	return 1;
}

// 0071E1E0  ui/ui_shared.cpp:484 (140417330): the text up to a semicolon outside quotes, or to its end; quotes around
// all of it become spaces. The length is always 1023.
int Command_Parse(const char **p, char *out, int)
{
	const int len = 1023;
	int count = 0, quoteCount = 0;
	char *firstQuote = nullptr, *lastQuote = nullptr;
	char *firstNonWhitespace = nullptr, *lastNonWhitespace = nullptr;
	out[0] = '\0';
	while (**p)
	{
		if (count == len)
			return 0;
		const char *in = *p;
		char *o = &out[count];
		*o = *in;
		if (*in == '"' && in[-1] != '\\')
		{
			++quoteCount;
			if (!firstQuote)
				firstQuote = o;
			lastQuote = o;
		}
		if (*in != ' ' && *in != '\t')
		{
			if (!firstNonWhitespace)
				firstNonWhitespace = o;
			if (*in != ';')
				lastNonWhitespace = o;
		}
		++*p;
		++count;
		if (*in == ';' && !(quoteCount & 1))
			break;
	}
	out[count] = '\0';
	if (quoteCount == 2 && firstQuote && lastQuote && firstQuote == firstNonWhitespace &&
	    lastQuote == lastNonWhitespace)
	{
		*firstQuote = ' ';
		*lastQuote = ' ';
	}
	return count > 0;
}

// 0071F100  ui/ui_shared.cpp:1059 (1404186D0)
void Script_SetColor(LocalClientNum_t, UiContext *dc, itemDef_s *item, const char **args)
{
	char name[1024];
	if (!String_Parse(args, name, sizeof(name)))
		return;
	vec4_t *out;
	if (!I_stricmp(name, "backcolor"))
	{
		out = &item->window.backColor;
		Window_AddDynamicFlags(dc->contextIndex, &item->window, WINDOW_BACKCOLOR_SET);
	}
	else if (!I_stricmp(name, "forecolor"))
	{
		out = &item->window.foreColor;
		Window_AddDynamicFlags(dc->contextIndex, &item->window, WINDOW_FORECOLOR_SET);
	}
	else if (!I_stricmp(name, "bordercolor"))
		out = &item->window.borderColor;
	else
		return;
	Color_Parse(args, out);
}

// 0072D0C0  ui/ui_shared.cpp:2315 (14041B040): not in a game
void Script_DeactivateBlur(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char **)
{
	for (const clientUIActive_t &client : clientUIActives)  // CL_AnyLocalClientStateActive, inline
		if ((client.flags & 1) && client.connectionState == CA_ACTIVE)
			return;
	RemoveMenuFromBlurStack(localClientNum, dc, item->parent->window.name);
}

// name made up (14041D040): the server has it in Script_Exec and Script_ExecNow
void Script_ExecCommand(LocalClientNum_t localClientNum, ControllerIndex_t controllerIndex, itemDef_s *item,
                        const char **args, TextCallback textCallback)
{
	char command[1024];
	if (!Command_Parse(args, command, sizeof(command) - 1))
		return;
	I_strncat(command, sizeof(command), "\n");
	textCallback(localClientNum, controllerIndex, item, command);
}

// 00721220  ui/ui_shared.cpp:2908 (14041D1F0)
void Script_Exec(LocalClientNum_t localClientNum, UiContext *, itemDef_s *item, const char **args)
{
	Script_ExecCommand(localClientNum, Com_LocalClient_GetControllerIndex(localClientNum), item, args,
	                   Script_AddTextWrapper);
}

// 007212C0  ui/ui_shared.cpp:2917 (14041D240)
void Script_ExecNow(LocalClientNum_t localClientNum, UiContext *, itemDef_s *item, const char **args)
{
	Script_ExecCommand(localClientNum, Com_LocalClient_GetControllerIndex(localClientNum), item, args,
	                   Cbuf_ExecuteBufferUI);
}

// 00722230  ui/ui_shared.cpp:4292 (14041EFA0): showitem
void UI_ShowItem_f()
{
	itemDef_s *item = Cmd_ItemDef();
	if (!item)
		return;
	const UIContextIndex_t contextIndex = Com_LocalClient_GetUIContextIndex(LOCAL_CLIENT_0);
	if (Cmd_Argc() == 2 && !(item = Menu_FindItemByName(item->parent, Cmd_Argv(1))))
		return;
	Window_AddDynamicFlags(contextIndex, &item->window, WINDOW_VISIBLE);
}

// 007222C0  ui/ui_shared.cpp:4314 (14041F040): hideitem
void UI_HideItem_f()
{
	itemDef_s *item = Cmd_ItemDef();
	if (!item)
		return;
	const UIContextIndex_t contextIndex = Com_LocalClient_GetUIContextIndex(LOCAL_CLIENT_0);
	if (Cmd_Argc() == 2 && !(item = Menu_FindItemByName(item->parent, Cmd_Argv(1))))
		return;
	Window_RemoveDynamicFlags(contextIndex, &item->window, WINDOW_VISIBLE);
}

// 00732DA0  ui/ui_shared.cpp:4357 (14041F1A0): openmenu
void UI_OpenMenu_f()
{
	Menus_OpenByName(LOCAL_CLIENT_0, &store_uiRefresh_info.uiDC, Cmd_Argv(1));
}

// 0072D660  ui/ui_shared.cpp:4366 (14041F200): closemenu
void UI_CloseMenu_f()
{
	UiContext *dc = &store_uiRefresh_info.uiDC;
	menuDef_t *menu = Menus_FindByName(dc, Cmd_Argv(1));
	if (!menu)
		return;
	dc->enableSlideAndFadeEffectForMenu = true;
	Menus_Close(LOCAL_CLIENT_0, dc, menu);
}

// 00732DC0  ui/ui_shared.cpp:4374 (14041F280): openmenuimmediate
void UI_OpenMenuImmediate_f()
{
	Menus_OpenImmediateByName(LOCAL_CLIENT_0, &store_uiRefresh_info.uiDC, Cmd_Argv(1));
}

// 007223B0  ui/ui_shared.cpp:4390 (14041F360): changeMenuOpenSlideDirection
void UI_ChangeMenuOpenSlideDirection_f()
{
	if (Cmd_Argc() != 3)
		return;
	menuDef_t *menu = Menus_FindByName(&store_uiRefresh_info.uiDC, Cmd_Argv(1));
	if (!menu)
		return;
	const int direction = atoi(Cmd_Argv(2));
	if (direction >= 0 && direction <= 3)
		menu->openSlideDirection = direction;
}

// 00722450  ui/ui_shared.cpp:4422 (14041F410): changeMenuCloseSlideDirection
void UI_ChangeMenuCloseSlideDirection_f()
{
	if (Cmd_Argc() != 3)
		return;
	menuDef_t *menu = Menus_FindByName(&store_uiRefresh_info.uiDC, Cmd_Argv(1));
	if (!menu)
		return;
	const int direction = atoi(Cmd_Argv(2));
	if (direction >= 0 && direction <= 3)
		menu->closeSlideDirection = direction;
}

// how the ifs and elses of a script that were run came out
struct nestingStackElem_t
{
	int constructID;
	int blockID;
	bool outcome;
};
struct nestingStack_t
{
	int top;
	nestingStackElem_t members[64];
};

// ui/ui_shared.cpp (inlined): every if around it came out as this place in it needs
static inline bool Item_ArePrereqsSatisfied(const GenericEventScript *script, const nestingStack_t *stack)
{
	for (const ScriptCondition *condition = script->prerequisites; condition; condition = condition->next)
	{
		bool satisfied = false;
		for (int i = 0; i < stack->top; ++i)
			if (stack->members[i].constructID == condition->constructID &&
			    stack->members[i].blockID == condition->blockID &&
			    stack->members[i].outcome == condition->fireOnTrue)
				satisfied = true;
		if (!satisfied)
			return false;
	}
	return true;
}

// 00721E10  ui/ui_shared.cpp:4019 (inlined), with IsExpressionTrue
static inline bool Item_IsConditionSatisfied(LocalClientNum_t localClientNum, itemDef_s *item, GenericEventScript *script)
{
	// the Store tests the first 32 bits of the statement, where the server's has the file name's pointer
	if (!*reinterpret_cast<const int *>(&script->condition))
		return false;
	Operand result;
	bool value = false;
	if (EvaluateExpression(localClientNum, item, &script->condition, &result))
	{
		if (result.dataType == VAL_FLOAT)
			value = static_cast<int>(result.internals.floatVal) != 0;
		else if (result.dataType == VAL_INT)
			value = result.internals.intVal != 0;
		else
			value = atoi(result.internals.string) != 0;
	}
	return script->fireOnTrue ? value : !value;
}

// 007280D0  ui/ui_shared.cpp:4065 (14041E590)
void Item_RunSingleEventScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item,
                               GenericEventScript *script)
{
	nestingStack_t stack;
	stack.top = 0;
	for (; script; script = script->next)
	{
		if (!script->blockID && !script->constructID)
		{
			Item_RunScript(localClientNum, dc, item, script->action);
			continue;
		}
		bool outcome = false;
		if (Item_ArePrereqsSatisfied(script, &stack))
		{
			if (script->type == 3)
				outcome = true;
			else
			{
				int i;
				for (i = 0; i < stack.top; ++i)
					if (stack.members[i].blockID == script->blockID &&
					    stack.members[i].constructID == script->constructID)
						break;
				outcome = i < stack.top ? stack.members[i].outcome
				                        : Item_IsConditionSatisfied(localClientNum, item, script);
			}
			if (outcome)
				Item_RunScript(localClientNum, dc, item, script->action);
		}
		if (stack.top >= 64)
			continue;
		stack.members[stack.top].blockID = script->blockID;
		stack.members[stack.top].constructID = script->constructID;
		stack.members[stack.top].outcome = outcome;
		++stack.top;
	}
}

// 00728DA0  ui/ui_shared.cpp:7512 (1404263D0): the menu's own script for the key, then those of its items that show and
// have the focus. The scripts are given an item of which only the parent is set (an original bug, as in the server).
int Menu_CheckOnKey(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu, int key)
{
	itemDef_s it;
	it.parent = menu;
	for (ItemKeyHandler *handler = menu->onKey; handler; handler = handler->next)
	{
		if (handler->key != key)
			continue;
		Item_RunSingleEventScript(localClientNum, dc, &it, handler->keyScript);
		return 1;
	}
	for (int i = 0; i < menu->itemCount; ++i)
	{
		itemDef_s *item = menu->items[i];
		if (!Item_IsFocusDefType(item))
			continue;
		const int flags = item->window.dynamicFlags[dc->contextIndex];
		if (!(flags & WINDOW_VISIBLE) ||
		    (!(flags & WINDOW_HAS_FOCUS) && !(item->window.staticFlags & WINDOW_DECORATION)) ||
		    !Item_IsVisible(localClientNum, dc->contextIndex, item) ||
		    ((item->dvarFlags & 3) && !Item_EnableShowViaDvar(item, 1)))
			continue;
		const focusItemDef_s *focusDef = Item_GetFocusItemDef(item);
		if (!focusDef)
			continue;
		for (ItemKeyHandler *handler = focusDef->onKey; handler; handler = handler->next)
		{
			if (handler->key != key)
				continue;
			Item_RunSingleEventScript(localClientNum, dc, &it, handler->keyScript);
			return 1;
		}
	}
	return 0;
}

// 00732A00  ui/ui_shared.cpp:7343 (140425E40)
int Menus_OpenImmediateByName(LocalClientNum_t localClientNum, UiContext *dc, const char *p)
{
	T6_STATIC char lastMenuImmediate[1024] T6_AT("Menus_OpenImmediateByName", "lastMenu");
	if (menuDef_t *menu = Menus_FindByName(dc, p))
	{
		dc->enableSlideAndFadeEffectForMenu = false;
		Menus_Open(localClientNum, dc, menu);
		return 1;
	}
	if (strcmp(lastMenuImmediate, p))
		strcpy(lastMenuImmediate, p);  // the server says once that it isn't there
	return 0;
}

extern const dvar_t *ui_listboxIndex;
bool Menu_IsMenuOpenAndVisible(LocalClientNum_t localClientNum, const char *menuName);
void Item_RunEventScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char *name);

enum { FEEDER_DYNAMIC_MENU = 54 };  // name made up: a list whose rows a script filled in

// 0071DEE0  ui/ui_shared.cpp:349 (140416D70)
void Item_SetColor(UIContextIndex_t contextIndex, itemDef_s *item, const char *name, const vec4_t &color)
{
	vec4_t *out;
	if (!I_stricmp(name, "backcolor"))
		out = &item->window.backColor;
	else if (!I_stricmp(name, "forecolor"))
	{
		out = &item->window.foreColor;
		Window_AddDynamicFlags(contextIndex, &item->window, WINDOW_FORECOLOR_SET);
	}
	else if (!I_stricmp(name, "bordercolor"))
		out = &item->window.borderColor;
	else
		return;
	*out = color;
}

// 0071DFE0  ui/ui_shared.cpp:418 (1404170A0)
void LerpColor(const vec4_t &a, const vec4_t &b, vec4_t &c, float t)
{
	for (int i = 0; i < 4; ++i)
	{
		const float value = (b.v[i] - a.v[i]) * t + a.v[i];
		c.v[i] = !(value >= 0.0f) ? 0.0f : value > 1.0f ? 1.0f : value;
	}
}

// B1423: only the low 32 bits of filename are tested, even in this 64-bit build.
static bool HasRectExpression(const ExpressionStatement &statement)
{
	return static_cast<unsigned int>(reinterpret_cast<uintptr_t>(statement.filename)) != 0;
}

static float EvaluateRectExpression(LocalClientNum_t localClientNum, itemDef_s *item, ExpressionStatement &statement)
{
	Operand result;
	if (!EvaluateExpression(localClientNum, item, &statement, &result))
		return 0.0f;
	if (result.dataType == VAL_FLOAT)
		return result.internals.floatVal;
	if (result.dataType == VAL_INT)
		return (float)result.internals.intVal;
	return (float)atof(result.internals.string);
}

// 0071F400  ui/ui_shared.cpp:1192 (140418B70)
void Item_LerpAnimationParameters(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item,
                                  float fraction)
{
	if (!item->animInfo)
		return;

	const float remaining = 1.0f - fraction;
	const auto rect = [&](ExpressionStatement rectData_s::*expr, float rectDef_s::*field) {
		if (item->rectExpData && HasRectExpression(item->rectExpData->*expr))
		{
			const float value = EvaluateRectExpression(localClientNum, item, item->rectExpData->*expr);
			return remaining * (item->animInfo->currentAnimState.rectClient.*field) + value * fraction;
		}
		return fraction * (item->animInfo->nextAnimState.rectClient.*field)
		     + remaining * (item->animInfo->currentAnimState.rectClient.*field);
	};
	windowDef_t &window = item->window;
	window.rectClient.x = rect(&rectData_s::rectXExp, &rectDef_s::x);
	window.rectClient.y = rect(&rectData_s::rectYExp, &rectDef_s::y);
	window.rectClient.w = rect(&rectData_s::rectWExp, &rectDef_s::w);
	window.rectClient.h = rect(&rectData_s::rectHExp, &rectDef_s::h);

	const animParamsDef_t &a = item->animInfo->currentAnimState;
	const animParamsDef_t &b = item->animInfo->nextAnimState;
	window.borderSize = remaining * a.borderSize + fraction * b.borderSize;
	window.rotation = remaining * a.rotation + fraction * b.rotation;
	LerpColor(a.foreColor, b.foreColor, window.foreColor, fraction);
	LerpColor(a.backColor, b.backColor, window.backColor, fraction);
	LerpColor(a.borderColor, b.borderColor, window.borderColor, fraction);
	LerpColor(a.outlineColor, b.outlineColor, window.outlineColor, fraction);
	if (Item_IsTextDefType(item))
		item->typeData.textDef->textscale = fraction * b.textScale + remaining * a.textScale;
}

void Item_PropertiesToAnimState(itemDef_s *item, animParamsDef_t *state);
void Item_UpdateAnimation(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item);

// 0072BB80  ui/ui_shared.cpp:1277 (1404190E0)
void Item_AnimateToState(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, animParamsDef_t *state,
                         int milliseconds, bool useSystemTime)
{
	if (!item->animInfo)
		return;
	const bool interrupted = item->animInfo->animating != 0;
	if (interrupted)
		item->animInfo->animating = 0;
	Item_PropertiesToAnimState(item, &item->animInfo->currentAnimState);
	if (item->rectExpData)
	{
		// An interrupted animation starts at the displayed rectangle. Otherwise the x and y expressions
		// are relative to the parent menu, and the width and height are used directly.
		const auto start = [&](ExpressionStatement &expr, float rectDef_s::*field, bool relative) {
			if (!HasRectExpression(expr))
				return;
			float value;
			if (interrupted)
				value = item->window.rect.*field;
			else
			{
				value = EvaluateRectExpression(localClientNum, item, expr);
				if (relative)
					value += item->parent->window.rect.*field;
			}
			item->animInfo->currentAnimState.rectClient.*field = value;
		};
		start(item->rectExpData->rectXExp, &rectDef_s::x, true);
		start(item->rectExpData->rectYExp, &rectDef_s::y, true);
		start(item->rectExpData->rectWExp, &rectDef_s::w, false);
		start(item->rectExpData->rectHExp, &rectDef_s::h, false);
	}

	item->animInfo->nextAnimState = *state;
	// B0912: CVTTSS2SI yields INT_MIN for an invalid duration, including a missing speed dvar.
	const float duration = (float)milliseconds / Dvar_GetFloat(ui_animSpeedScale);
	item->animInfo->animDuration = duration >= -2147483648.0f && duration < 2147483648.0f
	                                  ? (int)duration : (-2147483647 - 1);
	item->animInfo->animStartTime = useSystemTime ? Sys_Milliseconds() : dc->realTime;
	item->animInfo->animating = useSystemTime ? 2 : 1;
	Item_UpdateAnimation(localClientNum, dc, item);
}

// 0071EFF0  ui/ui_shared.cpp:1010 (1404184C0): the index-th item with this name or in this group; with a * only what is
// before it is compared, and by case
itemDef_s *Menu_GetMatchingItemByNumber(menuDef_t *menu, int index, const char *name)
{
	const char *star = strstr(name, "*");
	const int wildcard = star ? (int)(star - name) : -1;
	int count = 0;
	for (int i = 0; i < menu->itemCount; ++i)
	{
		itemDef_s *item = menu->items[i];
		const auto matches = [&](const char *text) {
			return text && !(wildcard == -1 ? I_stricmp(text, name) : I_strncmp(text, name, wildcard));
		};
		if (!matches(item->window.name) && !matches(item->window.group))
			continue;
		if (count == index)
			return menu->items[i];
		++count;
	}
	return nullptr;
}

// ui/ui_shared.cpp (inlined): the tallest it is in any of its animation states
static inline float Item_ListBox_GetMaxHeight(LocalClientNum_t localClientNum, itemDef_s *item)
{
	float height = item->window.rect.h;
	if (!item->animInfo)
		return height;
	if (item->rectExpData && HasRectExpression(item->rectExpData->rectHExp))
	{
		const float value = EvaluateRectExpression(localClientNum, item, item->rectExpData->rectHExp);
		if (value > height)
			height = value;
	}
	for (int i = 0; i < item->animInfo->animStateCount; ++i)
	{
		if (item->animInfo->animStates[i]->rectClient.h > height)
			height = item->animInfo->animStates[i]->rectClient.h;
	}
	return height;
}

// 00722BF0  ui/ui_shared.cpp:5058 (140421300): how many rows, or columns, can be seen
int Item_ListBox_Viewmax(LocalClientNum_t localClientNum, UIContextIndex_t, itemDef_s *item)
{
	const listBoxDef_s *listPtr = Item_GetListBoxDef(item);
	float totalSize;
	float unitSize;
	if (item->window.staticFlags & WINDOW_HORIZONTAL)
	{
		totalSize = item->window.rect.w - 2.0f;
		unitSize = listPtr->elementWidth;
	}
	else
	{
		totalSize = Item_ListBox_GetMaxHeight(localClientNum, item) - 2.0f;
		unitSize = listPtr->elementHeight;
	}
	if (totalSize <= 0.0f)
		totalSize = 0.0f;
	return (int)(totalSize / unitSize);
}

// 00728AB0  ui/ui_shared.cpp:5590 (140422310): scrolls by one row once the cursor is past the middle
void Item_ListBox_SetCursorPos(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item, int max,
                               int viewmax, int newCursorPos)
{
	listBoxDef_s *listPtr = Item_GetListBoxDef(item);
	const int delta = newCursorPos - listPtr->cursorPos[contextIndex];
	listPtr->cursorPos[contextIndex] = newCursorPos;
	if (listPtr->special != FEEDER_DYNAMIC_MENU)
	{
		const int start = listPtr->startPos[contextIndex];
		if (!newCursorPos)
			listPtr->startPos[contextIndex] = 0;
		else if (newCursorPos == max)
			listPtr->startPos[contextIndex] = max < viewmax ? 0 : max - viewmax + 1;
		else if (delta > 0)
		{
			if (start + viewmax <= max && newCursorPos > viewmax / 2 + start)
				listPtr->startPos[contextIndex] = start + 1;
		}
		else if (delta < 0 && start > 0 && newCursorPos < viewmax / 2 - (max % 2 == 0) + start)
			listPtr->startPos[contextIndex] = start - 1;
	}
	Dvar_SetInt(ui_listboxIndex, newCursorPos - listPtr->startPos[contextIndex]);
	UI_FeederSelection(localClientNum, contextIndex, listPtr->special, newCursorPos);
	UiContext *dc = &store_uiRefresh_info.uiDC;
	if (listPtr->special == FEEDER_DYNAMIC_MENU)
	{
		const char *eventName = listPtr->rows[listPtr->cursorPos[contextIndex]].onFocusEventName;
		if (*eventName)
			Item_RunEventScript(localClientNum, dc, item, eventName);
	}
	if (item->parent->window.name && Menu_IsMenuOpenAndVisible(localClientNum, item->parent->window.name))
		Item_RunEventScript(localClientNum, dc, item, "onListboxSelectionChange");
}

// 0073C290  ui/ui_utils.cpp:595 (14043A460)
void Item_PropertiesToAnimState(itemDef_s *item, animParamsDef_t *animParams)
{
	animParams->name = item->window.name;
	animParams->rectClient = item->window.rectClient;
	animParams->borderSize = item->window.borderSize;
	animParams->rotation = item->window.rotation;
	animParams->foreColor = item->window.foreColor;
	animParams->backColor = item->window.backColor;
	animParams->borderColor = item->window.borderColor;
	animParams->outlineColor = item->window.outlineColor;
	if (const textDef_s *textDef = Item_GetTextDef(item))
		animParams->textScale = textDef->textscale;
}
#endif
