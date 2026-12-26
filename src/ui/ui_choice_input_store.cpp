// ui/ui_shared.cpp, Store builds. Keyboard and mouse input for menu choices.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include <stdlib.h>
#include "ui/ui_item_input_store.h"

int Item_DvarEnum_EnumIndex(itemDef_s *item);

// 00723420  ui/ui_shared.cpp:6002 (140422F90). Inlined into Item_HandleKey in Campaign.
int Item_YesNo_HandleKey(UiContext *dc, itemDef_s *item, int key)
{
	if (!item->dvar || !Item_ShouldHandleKey(dc, item, key))
		return 0;
	switch (key)
	{
	case K_MOUSE1: case K_MOUSE2: case K_MOUSE3:
	case K_LEFTARROW: case K_RIGHTARROW: case K_PGDN: case K_PGUP: case K_ENTER:
		break;
	default:
		return 0;
	}
	char dvarString[25];
	I_strncpyz(dvarString, Dvar_GetVariantString(Dvar_FindVar(item->dvar)), sizeof(dvarString));
	Item_SetDvar(item->dvar, va("%i", !atoi(dvarString)));
	return 1;
}

static int NextSetting(int key, int current, int count)
{
	if (!count)
		return 0;
	switch (key)
	{
	case K_RIGHTARROW: case K_PGDN: case K_MOUSE1: case K_MOUSE3:
	case K_ENTER: case K_DPAD_RIGHT: case K_APAD_RIGHT:
		return (current + 1) % count;
	case K_LEFTARROW: case K_PGUP: case K_MOUSE2: case K_DPAD_LEFT: case K_APAD_LEFT:
		return (current + count - 1) % count;
	default:
		return current;
	}
}

// 00723ED0  ui/ui_shared.cpp:6375 (140423900)
int Item_DvarEnum_HandleKey(UiContext *dc, itemDef_s *item, int key)
{
	if (!Item_ShouldHandleKey(dc, item, key))
		return 0;
	const int current = Item_DvarEnum_EnumIndex(item);
	const enumDvarDef_s *def =
	    item->dataType == 11 ? item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.enumDvar : nullptr;
	const dvar_t *dvar = Dvar_FindVar(def->enumDvarName);
	const int count = dvar && dvar->type == DVAR_TYPE_ENUM ? dvar->domain.enumeration.stringCount : 0;
	const int next = NextSetting(key, current, count);
	if (next == current)
		return 0;
	Item_SetDvar(item->dvar, va("%i", next));
	return 1;
}

// 00723590 / 00723670: the two value lookups share the same list layout.
static int MultiIndex(const multiDef_s *multi, const char *value)
{
	if (!value || !*value)
		return 0;
	if (multi->strDef)
	{
		for (int i = 0; i < multi->count; ++i)
			if (!I_stricmp(value, multi->dvarStr[i]))
				return i;
	}
	else
	{
		const float number = (float)atof(value);
		for (int i = 0; i < multi->count; ++i)
		{
			// UCOMISS followed by JE also accepts unordered operands.
			if (!(number < multi->dvarValue[i] || number > multi->dvarValue[i]))
				return i;
		}
	}
	return 0;
}

static int HandleMultiKey(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, int key, bool profile)
{
	const multiDef_s *multi = item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;
	if (!multi || !Item_ShouldHandleKey(dc, item, key))
		return 0;
	const multiDef_s *list = item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;
	int current = 0;
	if (list)
	{
		const char *value = profile
		    ? GamerProfile_GetVariableAsString(item->profileVar, Com_LocalClient_GetControllerIndex(localClientNum))
		    : Dvar_GetVariantString(Dvar_FindVar(item->dvar));
		current = MultiIndex(list, value);
	}
	list = item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;
	const int count = list ? list->count : 0;
	int next = NextSetting(key, current, count);
	if (next == current || multi->actionOnEnterPressOnly)
		return 0;
	// B1319: there is no exit if every display string is missing or empty.
	while (!multi->dvarList[next] || !*multi->dvarList[next])
		next = NextSetting(key, next, count);
	const char *value = multi->strDef ? multi->dvarStr[next] : va("%g", multi->dvarValue[next]);
	if (profile)
		GamerProfile_SetVariableFromString_Internal(item->profileVar, Com_LocalClient_GetControllerIndex(localClientNum),
		                                            -1, value);
	else
		Item_SetDvar(item->dvar, value);
	return 1;
}

// 00723BE0  ui/ui_shared.cpp:6297 (140423260)
int Item_Multi_HandleKey(UiContext *dc, itemDef_s *item, int key)
{
	return HandleMultiKey(LOCAL_CLIENT_0, dc, item, key, false);
}

// 00723D60  ui/ui_shared.cpp:6336 (1404235C0)
int Item_ProfileMulti_HandleKey(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, int key)
{
	return HandleMultiKey(localClientNum, dc, item, key, true);
}
#endif
