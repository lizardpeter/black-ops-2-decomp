// lui/lui_cod_functions.cpp: the game's functions the LUI menus call (Engine.*, registered by name in Store MP
// 1406B1770). The reference server has no LUI: names are the Xbox 360 client MAP's (LUI_CoD_Functions.obj).
#ifdef T6_STORE

#include "bgame/bg_unlockables_store.h"
#include "lui/hks.h"

enum luiReturnCount_e
{
	LUI_RETURN_0 = 0,  // names made up: how many values the function leaves for Lua
	LUI_RETURN_1 = 1,
};

namespace LUI
{
// 1406C02B0  "SetClassItem" (controller, class, loadout slot name, item): -1 equips nothing.
luiReturnCount_e LUI_CoD_LuaCall_SetClassItem(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = (ControllerIndex_t)lua_tointeger(luaVM, 1);
	const loadoutClass_t customClass = (loadoutClass_t)lua_tointeger(luaVM, 2);
	const char *loadoutName = lua_tostring(luaVM, 3);
	const int itemIndex = lua_tointeger(luaVM, 4);
	if (itemIndex != -1)
	{
		const CACRoot cacRoot = BG_UnlockablesGetLocalCACRoot(controllerIndex, customClass);
		BG_UnlockablesEquipClassToSlot(cacRoot, customClass, itemIndex, loadoutName);
	}
	return LUI_RETURN_0;
}

// 1406C16E0  "GetCurrentTokens" (controller, item group name): the unlock tokens left for the group's items.
luiReturnCount_e LUI_CoD_LuaCall_GetCurrentTokens(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = (ControllerIndex_t)lua_tointeger(luaVM, 1);
	const itemGroup_t group = BG_UnlockablesGetItemGroupFromName(lua_tostring(luaVM, 2));
	// BG_UnlockablesGetUnlockIndexFromGroup (004108E0), inlined
	const int unlockIndex = (unsigned int)group < ITEMGROUP_COUNT ? s_unlockableItemsShared.itemGroupToUnlock[group] : -1;
	lua_pushnumber(luaVM, (float)BG_UnlockablesGetCurrentUnlocks(controllerIndex, unlockIndex));
	return LUI_RETURN_1;
}

// 1406C1F90  "GetItemAttachmentLocked" (controller, item, attachment): a number, 0 or 1.
luiReturnCount_e LUI_CoD_LuaCall_GetItemAttachmentLocked(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = (ControllerIndex_t)lua_tointeger(luaVM, 1);
	const int itemIndex = lua_tointeger(luaVM, 2);
	const int attachmentNum = lua_tointeger(luaVM, 3);
	lua_pushnumber(luaVM, (float)BG_UnlockablesIsItemAttachmentLocked(controllerIndex, itemIndex, attachmentNum));
	return LUI_RETURN_1;
}

// 1406C2030  "GetItemOptionLocked" (controller, item, weapon option): a boolean.
luiReturnCount_e LUI_CoD_LuaCall_GetItemOptionLocked(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = (ControllerIndex_t)lua_tointeger(luaVM, 1);
	const int itemIndex = lua_tointeger(luaVM, 2);
	const int optionIndex = lua_tointeger(luaVM, 3);
	lua_pushboolean(luaVM, BG_UnlockablesItemOptionLocked(controllerIndex, itemIndex, optionIndex));
	return LUI_RETURN_1;
}
}
#endif
