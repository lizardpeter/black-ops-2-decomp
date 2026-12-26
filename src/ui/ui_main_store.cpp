// ui/ui_main.cpp, ui/ui_feeders.cpp, ui/ui_utils.cpp, ui/ui_keyboard.cpp, ui/ui_screenshot.cpp, ui_mp/ui_main_mp.cpp,
// stringed/stringed_hooks.cpp (Store builds): the menus' small parts
#define T6_SOURCE "ui/ui_main.cpp"
#ifdef T6_STORE

#include <stdlib.h>
#include <string.h>

#include "client/client.h"
#include "database/db_registry.h"
#include "game/g_scr_main_store.h"
#include "gfx_d3d/r_draw_commands_store.h"
#include "live/live.h"
#include "ui/ui.h"
#include "ui/ui_main_store.h"
#include "ui/ui_screenshot_store.h"
#include "universal/com_expressions.h"
#include "universal/com_stringtable_store.h"
#include "universal/q_shared.h"
#include "universal/dvar.h"

const char *Clan_GetName(ControllerIndex_t controllerIndex);
bool LiveStats_SetClanTagText(ControllerIndex_t controllerIndex, const char *clanTag);
void CL_SanitizeClanName(ControllerIndex_t controllerIndex);
bool UI_CheckCODClanTag(const char *clanTag);
int LiveTracker_WriteByID(int column, unsigned long long xuid, int value);
bool Menu_IsVisible(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu);
int Menus_AnyFullScreenVisible(UiContext *dc);
void Menus_CloseAll(LocalClientNum_t localClientNum, UiContext *dc);
void Item_RunEventScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char *name);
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

// 00713050  ui/ui_main.cpp:4891 (140404150)
void UI_CloseFromMenuToTopOfStack(LocalClientNum_t localClientNum, const char *menuName)
{
	UiContext *dc = &store_uiRefresh_info.uiDC;
	menuDef_t *menu = Menus_FindByName(dc, menuName);
	if (!menu)
		return;
	for (int i = dc->openMenuCount - 1; i >= 0; --i)
	{
		if (dc->menuStack[i].menu != menu)
			continue;
		dc->enableSlideAndFadeEffectForMenu = false;
		// Close events can change the stack, so read its top again after each close.
		while (dc->openMenuCount && dc->menuStack[dc->openMenuCount - 1].menu != menu)
			Menus_Close(localClientNum, dc, dc->menuStack[dc->openMenuCount - 1].menu);
		Menus_Close(localClientNum, dc, menu);
		return;
	}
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

#ifndef T6_STORE_SP
// 140409540, name made up: UI_OwnerDraw looks up the current net map's preview before UI_DrawHandlePic.
Material *UI_GetMapLevelshot(int mapIndex)
{
	// B1357: even with no maps loaded, the first cache slot is consulted.
	if (mapIndex < 0 || mapIndex >= sharedUiInfo.mapCount)
		mapIndex = 0;
	mapInfo &map = sharedUiInfo.mapList[mapIndex];
	if (!map.levelshot)
		map.levelshot = map.levelshotName[0] ? Material_RegisterHandle(map.levelshotName, 3, true, -1)
		                                     : store_defaultMaterial;
	return map.levelshot;
}
#endif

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
	const unsigned long long bits = store_uiVisibility.visibilityBits[localClientNum];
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

// 140415910, not in the server: kinds 1 to 3 are looked up, every other is the one that was made here
bool UI_Screenshot_IsReady(int kind, unsigned long long owner)
{
	const screenshot_t *screenshot = nullptr;
	if ((unsigned int)(kind - 1) > 2)
		screenshot = &s_ownScreenshot;
	else
	{
		for (int i = 0; i < MAX_SCREENSHOTS; ++i)
		{
			if (s_screenshotKeys[i].owner == owner && s_screenshotKeys[i].kind == kind)
			{
				screenshot = &s_screenshots[i];
				break;
			}
		}
	}
	return screenshot && screenshot->state == 4;
}

extern const dvar_t *ui_email_address;
extern char last_email_sent[64];
int UI_Keyboard_ParseEmail(const char *address);
enum RecordEventType { DW_EVENT_EMAIL = 5 };
void dwRecordEventFormat(ControllerIndex_t controllerIndex, RecordEventType type, const char *format, ...);

// 0070DE80  ui/ui_keyboard.cpp:567 (1403F9030): an address is sent once
void UI_Keyboard_CheckValidEmail()
{
	if (!UI_Keyboard_ParseEmail(Store_DvarGetString(ui_email_address)))
	{
		UI_OpenMenu(LOCAL_CLIENT_0, "email_rejected");
		return;
	}
	UI_OpenMenu(LOCAL_CLIENT_0, "email_accepted");
	const char *address = Store_DvarGetString(ui_email_address);
	if (I_strncmp(address, last_email_sent, sizeof(last_email_sent)))
	{
		I_strncpyz(last_email_sent, address, sizeof(last_email_sent));
		dwRecordEventFormat(CONTROLLER_INDEX_0, DW_EVENT_EMAIL, "EMAIL:%s", address);
	}
}

extern "C" int rand(void);
extern "C" void srand(unsigned int seed);
bool G_ExitAfterConnectPaths();
int Cmd_Argc();
const char *Cmd_Argv(int argIndex);
int Sys_Milliseconds();
extern const dvar_t *loc_language;

dvar_t *Dvar_FindMalleableVar(const char *dvarName);
void Dvar_SetString(const dvar_t *dvar, const char *value);
const dvar_t *_Dvar_RegisterString(const char *dvarName, const char *value, unsigned int flags);

// 00711490  ui/ui_main.cpp:2738 (1403FF700)
void UI_FilterStringForButtonAnimation(char *str, unsigned int strMaxSize)
{
	if (Dvar_GetInt(loc_language) == 10 || Sys_Milliseconds() % 1000 <= 800)
		return;
	// B0913: the original checks the next character before testing the size.
	for (unsigned int i = 0; str[i] && i < strMaxSize; ++i)
	{
		if (str[i] == 0x10)
			str[i] = (char)0xBC;
		else if (str[i] == 0x11)
			str[i] = (char)0xBD;
	}
}

// 0073CBE0  ui/ui_utils.cpp:999 (14043AE70): selectStringTableEntryInDvar <table> <column> <dvar>: any row's
void CL_SelectStringTableEntryInDvar_f()
{
	enum { DVAR_EXTERNAL = 0x4000 };
	if (G_ExitAfterConnectPaths() || Cmd_Argc() < 4)
		return;
	const StringTable *table;
	StringTable_GetAsset(Cmd_Argv(1), &table);
	srand(Sys_Milliseconds());
	const int row = (int)((float)table->rowCount * (float)rand() * (1.0f / 32767.0f));
	const char *dvarName = Cmd_Argv(3);
	const dvar_t *dvar = dvarName && *dvarName ? Dvar_FindMalleableVar(dvarName) : nullptr;  // Dvar_FindVar, inlined
	const char *value = StringTable_GetColumnValueForRow(table, row, atoi(Cmd_Argv(2)));
	if (dvar)
		Dvar_SetString(dvar, value);
	else
		_Dvar_RegisterString(dvarName, value, DVAR_EXTERNAL);
}

// 007135D0  ui/ui_main.cpp:1590 (1403FD730): the map's own name for one that isn't in the list
const char *UI_GetMapDisplayName(const char *pszMap)
{
	const int mapCount = sharedUiInfo.mapCount;
	for (int i = 0; i < mapCount; ++i)
	{
		if (I_stricmp(pszMap, sharedUiInfo.mapList[i].mapLoadName) == 0)
			return UI_SafeTranslateString(sharedUiInfo.mapList[i].mapName);
	}
	return pszMap;
}

// ui/ui_main.cpp's CheckCurrentChar (inlined)
static inline bool CheckCurrentChar(char c, const char *allowed)
{
	for (; *allowed; ++allowed)
	{
		if (*allowed == c)
			return true;
	}
	return false;
}

// 007119C0  ui/ui_main.cpp:3089 (1403FFF00): a tag that reads as "3arc" or begins like "COD", in any of the letters and
// signs that look like it
bool UI_CheckCODClanTag(const char *clanTag)
{
	if (!clanTag || strlen(clanTag) < 3)
		return false;
	if (strlen(clanTag) == 4 && I_stricmp("3arc", clanTag) == 0)
		return true;
	return CheckCurrentChar(clanTag[0], "Cc\xC7\xE7([{") &&
	       CheckCurrentChar(clanTag[1], "Oo0\xF3\xF3\xF4\xF5\xF6\xF8\xD2\xD3\xD4\xD5\xD6\xD8") &&
	       CheckCurrentChar(clanTag[2], "Dd");
}

// 0070DD70  ui/ui_keyboard.cpp:453 (1403F8EE0): whether a text can be an e-mail address: words, or texts in quotation
// marks, with dots between; an @; and a domain with a dot
int UI_Keyboard_ParseEmail(const char *address)
{
	static const char *const specials = "()<>@,;:\\\"[]";
	int count = 0;
	const char *c = address;
	for (; *c; ++c)
	{
		if (*c == '"' && (c == address || c[-1] == '.' || c[-1] == '"'))
		{
			while (*++c)
			{
				if (*c == '"')
					break;
				if (*c == '\\' && *++c == ' ')
					continue;
				if (*c < ' ' || *c > '~')
					return 0;
			}
			if (!*c++)
				return 0;
			if (*c == '@')
				break;
			if (*c != '.')
				return 0;
			continue;
		}
		if (*c == '@')
			break;
		if (*c <= ' ' || *c > '~' || strchr(specials, *c))
			return 0;
	}
	if (c == address || c[-1] == '.')
		return 0;
	const char *domain = ++c;
	if (!*c)
		return 0;
	do
	{
		if (*c == '.')
		{
			if (c == domain || c[-1] == '.')
				return 0;
			++count;
		}
		if (*c <= ' ' || *c > '~' || strchr(specials, *c))
			return 0;
	} while (*++c);
	return count >= 1;
}
#endif
