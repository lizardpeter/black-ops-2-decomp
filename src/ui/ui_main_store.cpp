// ui/ui_main.cpp, ui/ui_feeders.cpp, ui/ui_utils.cpp, ui/ui_keyboard.cpp, ui/ui_screenshot.cpp, ui_mp/ui_main_mp.cpp,
// stringed/stringed_hooks.cpp (Store builds): the menus' small parts
#define T6_SOURCE "ui/ui_main.cpp"
#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "client/client.h"
#include "database/db_registry.h"
#include "game/g_scr_main_store.h"
#include "live/live.h"
#include "ui/ui.h"
#include "ui/ui_main_store.h"
#include "universal/com_expressions.h"
#include "universal/q_shared.h"

const char *Clan_GetName(ControllerIndex_t controllerIndex);
bool LiveStats_SetClanTagText(ControllerIndex_t controllerIndex, const char *clanTag);
void CL_SanitizeClanName(ControllerIndex_t controllerIndex);
bool UI_CheckCODClanTag(const char *clanTag);
int LiveTracker_WriteByID(int column, unsigned long long xuid, int value);
bool Menu_IsVisible(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu);
int Menus_AnyFullScreenVisible(UiContext *dc);
void Menus_CloseAll(LocalClientNum_t localClientNum, UiContext *dc);
void Item_RunEventScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char *name);
void UI_FeederData(LocalClientNum_t localClientNum, itemDef_s *item, const char *key, const char **stringResult,
                   float *floatResult);
void UI_GetGameTypesList_FastFile();
bool EvaluateExpression(LocalClientNum_t localClientNum, itemDef_s *item, ExpressionStatement *statement, Operand *result);
void Cbuf_AddText(LocalClientNum_t localClientNum, const char *text);
int utf32_toupper(int c);
const char *utf8_to_utf32(const char *in, int len, int *out);

enum { TRACKER_CLAN_TAG_NOT_ALLOWED = 0x21 };  // name made up
extern char g_currentMapLoadName[];  // name made up: the map UI_GetMapLocationName looks for

// ui/ui_shared.cpp (inlined)
static inline bool Window_IsVisible(const windowDef_t *window, UIContextIndex_t contextIndex)
{
	return (window->dynamicFlags[contextIndex] & WINDOW_VISIBLE) != 0;
}

// 00711B20  ui/ui_main.cpp:3386 (140400040): the game makers' own tag is for them only
void UI_SetClanName(ControllerIndex_t controllerIndex, const char *clanName)
{
	enum { USER_TIER_DEVELOPER = 1, USER_TIER_SUPER = 2 };
	if (!clanName || !(int)strlen(clanName))
		return;
	LiveStats_SetClanTagText(controllerIndex, clanName);
	CL_SanitizeClanName(controllerIndex);
	if (!UI_CheckCODClanTag(Clan_GetName(controllerIndex)))
		return;
	const winUserData_t *user = &s_winUserData[controllerIndex];  // UI_CheckClanTagAllowed, inlined
	if (user->tier == USER_TIER_DEVELOPER || user->tier == USER_TIER_SUPER)
		return;
	LiveTracker_WriteByID(TRACKER_CLAN_TAG_NOT_ALLOWED, user->xuid, 1);
	LiveStats_SetClanTagText(controllerIndex, "");
}

// 00711BF0  ui/ui_main.cpp:3419 (140400130)
void UI_CheckClanNameCmd() { UI_SetClanName(CONTROLLER_INDEX_0, Clan_GetName(CONTROLLER_INDEX_0)); }

// 00711860  ui/ui_main.cpp:2911 (1403FFA90)
bool Menu_IsMenuOpenAndVisible(LocalClientNum_t localClientNum, const char *menuName)
{
	if (localClientNum == INVALID_LOCAL_CLIENT)
		return false;
	UiContext *dc = &store_uiRefresh_info.uiDC;
	menuDef_t *menu = Menus_FindByName(dc, menuName);
	if (!menu)
		return false;
	for (int i = dc->openMenuCount - 1; i >= 0; --i)  // Menus_MenuIsInStack, inlined
	{
		if (dc->menuStack[i].menu == menu)
			return Menu_IsVisible(localClientNum, dc, menu);
	}
	return false;
}

// 007117F0  ui/ui_main.cpp:2887 (1403FF9D0)
void UI_CloseFocusedMenu(LocalClientNum_t localClientNum)
{
	UiContext *dc = &store_uiRefresh_info.uiDC;
	if (dc->menuCount <= 0)
		return;
	for (int i = dc->openMenuCount - 1; i >= 0; --i)  // Menu_GetFocused, inlined
	{
		menuDef_t *menu = dc->menuStack[i].menu;
		const int flags = menu->window.dynamicFlags[dc->contextIndex];
		if ((flags & WINDOW_VISIBLE) && (flags & WINDOW_HAS_FOCUS))
		{
			if (!Menus_AnyFullScreenVisible(dc))
				Menus_CloseAll(localClientNum, dc);
			return;
		}
	}
	if (localClientNum != INVALID_LOCAL_CLIENT && (clientUIActives[0].keyCatchers & KEYCATCH_UI))
	{
		clientUIActives[0].keyCatchers &= ~KEYCATCH_UI;
		clientUIActives[localClientNum].flags &= ~0x40;
	}
}

// 0070C5B0  ui/ui_feeders.cpp:1774 (1403F54F0): an empty name is for the action of the chosen row
void UI_RaiseFeederEvent(LocalClientNum_t localClientNum, itemDef_s *item, const char *eventName)
{
	itemDef_s *feeder = Menu_GetMatchingItemByNumber(item->parent, 0, "dynamic_menu_feeder");
	if (!*eventName)
	{
		const char *action;
		float floatResult;
		UI_FeederData(localClientNum, feeder, "action", &action, &floatResult);
		eventName = action;
	}
	Item_RunEventScript(localClientNum, &store_uiRefresh_info.uiDC, feeder, eventName);
}

// 00718870  ui_mp/ui_main_mp.cpp:2447 (1404083A0): the Store's is for the current map only
const char *UI_GetMapLocationName()
{
	for (int i = 0; i < sharedUiInfo.mapCount; ++i)
	{
		if (!I_stricmp(g_currentMapLoadName, sharedUiInfo.mapList[i].mapLoadName))
			return va("%s_LOC", sharedUiInfo.mapList[i].mapName);
	}
	return g_currentMapLoadName;
}

// 0073CB00  ui/ui_utils.cpp:927 (14043AD40)
void UI_GetGameTypesList()
{
	sharedUiInfo.numGameTypes = 0;
	sharedUiInfo.numJoinGameTypes = 0;
	I_strncpyz(sharedUiInfo.joinGameTypes[0].gameType, "All", sizeof(sharedUiInfo.joinGameTypes[0].gameType));
	sharedUiInfo.joinGameTypes[sharedUiInfo.numJoinGameTypes].gameTypeName[0] = '\0';
	++sharedUiInfo.numJoinGameTypes;
	UI_GetGameTypesList_FastFile();
	if (!sharedUiInfo.numGameTypes)
		Com_Error(ERR_FATAL, "\x15No game type scripts found in %sgametypes folder", "maps/mp/");
}

// 0073CD60  ui/ui_utils.cpp:179 (140439D80)
int Item_IsVisible(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item)
{
	enum { ITEM_DVAR_SHOW = 4, ITEM_DVAR_HIDE = 8 };
	if (!Window_IsVisible(&item->window, contextIndex))
		return 0;
	if ((item->dvarFlags & (ITEM_DVAR_SHOW | ITEM_DVAR_HIDE)) && !Item_EnableShowViaDvar(item, ITEM_DVAR_SHOW))
		return 0;
	const unsigned long long bits = sharedUiInfo.visibilityBits[localClientNum];
	if ((item->showBits & bits) != item->showBits || (item->hideBits | bits) != item->hideBits)
		return 0;
	// the Store tests the first 32 bits of the statement, where the server's has the file name's pointer
	if (!*reinterpret_cast<const int *>(&item->visibleExp))
		return 1;
	Operand result;  // IsExpressionTrue, inlined
	if (!EvaluateExpression(localClientNum, item, &item->visibleExp, &result))
		return 0;
	if (result.dataType == VAL_FLOAT)
		return (int)result.internals.floatVal != 0;
	if (result.dataType == VAL_INT)
		return result.internals.intVal != 0;
	return atoi(result.internals.string) != 0;
}

// 0070DF00  ui/ui_keyboard.cpp:591 (1403F9190)
void UI_Keyboard_EmailEntry_f()
{
	enum { KEYBOARD_TYPE_EMAIL = 2 };
	Cbuf_AddText(LOCAL_CLIENT_0, va("ui_keyboard_new %d ", KEYBOARD_TYPE_EMAIL));
}

// 007030A0  stringed/stringed_hooks.cpp:412 (1403E8C90)
const char *SE_GetString_FastFile(const char *psPackageAndStringReference)
{
	const XAssetHeader entry = DB_FindXAssetHeader(ASSET_TYPE_LOCALIZE_ENTRY, psPackageAndStringReference, true, -1);
	return entry.data ? *static_cast<const char *const *>(entry.data) : nullptr;
}

// 0076F680  universal/com_utf.cpp:471 (inlined). A bit too few bytes for 17 bits: 17 / 6 is 2, which hold 16.
static inline char *utf32_to_utf8(int in, char *out, int len)
{
	int bits = 0;
	for (unsigned int rest = in; rest; rest >>= 1)
		++bits;
	if (bits < 8)
	{
		*out = in & 0x7F;
		return out + 1;
	}
	const int extra = bits / 6;
	if (len <= extra)
		return out;
	for (int i = extra; i > 0; --i)
	{
		out[i] = (in & 0x3F) | 0x80;
		in >>= 6;
	}
	*out = (char)(-4 << (5 - extra) | in);
	return out + extra + 1;
}

// 007131B0  ui/ui_main.cpp:4990 (140404220)
const char *UI_ToUpper(const char *sourceString)
{
	char upperString[0x400];
	memset(upperString, 0, sizeof(upperString));
	const char *end = sourceString + strlen(sourceString);
	char *out = upperString;
	while (*sourceString)
	{
		int un32;
		sourceString = utf8_to_utf32(sourceString, (int)(end - sourceString), &un32);
		if (!un32)
			break;
		out = utf32_to_utf8(utf32_toupper(un32), out, (int)(upperString + sizeof(upperString) - out));
	}
	*out = '\0';
	return va("%s", upperString);
}
#endif
