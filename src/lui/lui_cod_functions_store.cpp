// lui/lui_cod_functions.cpp: the game's functions the LUI menus call (Engine.*, registered by name in Store MP
// 1406B1770). The reference server has no LUI: names are the Xbox 360 client MAP's (LUI_CoD_Functions.obj).
#ifdef T6_STORE

#include "bgame/bg_unlockables_store.h"
#include "bgame/bg_weapons_attachment_store.h"
#include "bgame/bg_public.h"
#include "client/cl_parse.h"
#include "live/live_stats_store.h"
#include "lui/lui_cod_functions_store.h"
#include "qcommon/com_gamemodes_store.h"
#include "ui/ui_emblem.h"

bool Com_GametypeSettings_IsItemIndexRestricted(int itemIndex, bool ignoreGametype);
bool Com_GametypeSettings_IsAttachmentIndexRestricted(int attachmentIndex, bool ignoreGametype);
void Com_GametypeSettings_SetItemIndexRestricted(int itemIndex, bool restricted);
void Com_GametypeSettings_SetAttachmentIndexRestricted(int attachmentIndex, bool restricted);
ddlPrimitiveTypes_e Com_GametypeSettings_GetDDLMemberTypeForSetting(const char *setting);
bool Com_GametypeSettings_SetFloat(const char *setting, float value);
bool Com_GametypeSettings_SetUInt(const char *setting, unsigned int value);
void BG_UnlockablesPermanentlyUnlockItem(ControllerIndex_t controllerIndex, int itemIndex);
void BG_UnlockablesPurchaseItem(ControllerIndex_t controllerIndex, int itemIndex, int cost);
int BG_UnlockablesGetCustomClassCount(ControllerIndex_t controllerIndex);
int BG_UnlockablesGetClassIndexFromName(const char *className);
void BG_UnlockablesPushItemsToLUIBySlotName(const char *slotName, lua_State *luaVM);
void BG_UnlockablesPushItemsToLUIByGroupName(const char *groupName, lua_State *luaVM);
bool BG_UnlockablesSetCurrentClassSetIndex(ControllerIndex_t controllerIndex, int classSetIndex);
int BG_UnlockablesGetCurrentClassSetIndex(ControllerIndex_t controllerIndex);
bool BG_UnlockablesIsAttachmentNew(ControllerIndex_t controllerIndex, int itemIndex, int attachmentNum);
bool BG_UnlockablesIsWeaponOptionNew(ControllerIndex_t controllerIndex, int itemIndex, int optionIndex);
int BG_UnlockablesGetLocalEquippedItemInSlot(ControllerIndex_t controllerIndex, loadoutClass_t customClass,
                                             const char *loadoutName);
int BG_UnlockablesGetUsedAllocation(const CACRoot &cacRoot, loadoutClass_t customClass);
bool BG_UnlockablesIsItemGroupNew(ControllerIndex_t controllerIndex, const char *groupName, const char *unknown);
bool BG_EmblemsIsIconNew(ControllerIndex_t controllerIndex, short iconIndex);
bool BG_EmblemsIsBackgroundNew(ControllerIndex_t controllerIndex, short backgroundIndex);
Weapon BG_GetWeaponForName(const char *name, int unknown);  // the server's takes only the name
char *va(const char *format, ...);
extern void *s_defaultEmblemBackgroundMaterial;  // name made up: for an index that isn't one
enum { LOADOUTSLOT_BONUSCARD1 = 37, BONUS_CARD_COUNT = 3 };
int BG_UnlockablesSetBonusCard(ControllerIndex_t controllerIndex, loadoutClass_t customClass, const char *cardName,
                               bool equip);  // name made up (14063E100)
unsigned int Com_GametypeSettings_GetUInt(const char *setting, bool getDefault);
float Com_GametypeSettings_GetFloat(const char *setting, bool getDefault);
extern CompositeEmblemLayer s_emblem[MAX_EMBLEM_LAYERS];
extern int s_totalRecentSavedColors;
extern int s_scaleMode;
extern WeaponOptionTableEntry s_weaponTableWeaponOptions[] __asm__(
    "t6s@bgame/bg_weapons_attachment.cpp@@s_weaponTableWeaponOptions");
extern int s_numweaponTableWeaponOptionsForGroup[6] __asm__(
    "t6s@bgame/bg_weapons_attachment.cpp@@s_numweaponTableWeaponOptionsForGroup");
extern const char *s_defaultClassNames[];
extern const dvar_t *tu8_useClassSets;
extern int s_currentPresetClassTeam;
extern short s_backgroundID;
extern unsigned char s_currentGametypeSettings[];
extern const ddlDef_t *s_gametypeSettingsDDL;  // name made up

// 0064CC10  bgame/bg_unlockable_items_mp.cpp (inlined)
static inline const itemInfo_t *LUI_GetItemInfo(int itemIndex)  // name made up: BG_UnlockablesGetItemInfo's
{
	if (itemIndex >= MAX_UNLOCKABLE_ITEMS || itemIndex == -1 || !s_unlockableItems.itemTable[itemIndex].isValid)
		return nullptr;
	return &s_unlockableItems.itemTable[itemIndex];
}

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

// 1406C0340  "GetClassItem" (controller, class, loadout slot name)
luiReturnCount_e LUI_CoD_LuaCall_GetClassItem(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const loadoutClass_t customClass = (loadoutClass_t)lua_tointeger(luaVM, 2);
	const char *loadoutName = lua_tostring(luaVM, 3);
	lua_pushnumber(luaVM, (float)BG_UnlockablesGetLocalEquippedItemInSlot(controllerIndex, customClass, loadoutName));
	return LUI_RETURN_1;
}

// 1406C0420  "IsItemNew" (controller, item)
luiReturnCount_e LUI_CoD_LuaCall_IsItemNew(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	lua_pushboolean(luaVM, BG_UnlockablesIsItemNew(controllerIndex, lua_tointeger(luaVM, 2)));
	return LUI_RETURN_1;
}

// 1406C0480  "SetItemAsOld" (controller, item)
luiReturnCount_e LUI_CoD_LuaCall_SetItemAsOld(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	BG_UnlockablesClearItemNew(controllerIndex, lua_tointeger(luaVM, 2));
	return LUI_RETURN_0;
}

// 1406C0550  "GetUnlockablesBySlotName"
luiReturnCount_e LUI_CoD_LuaCall_GetUnlockablesBySlotName(lua_State *luaVM)
{
	const char *slotName = lua_tostring(luaVM, 1);
	lua_createtable(luaVM, 0, 0);
	BG_UnlockablesPushItemsToLUIBySlotName(slotName, luaVM);
	return LUI_RETURN_1;
}

// 1406C0870  "GetUnlockablesByGroupName"
luiReturnCount_e LUI_CoD_LuaCall_GetUnlockablesByGroupName(lua_State *luaVM)
{
	const char *groupName = lua_tostring(luaVM, 1);
	lua_createtable(luaVM, 0, 0);
	BG_UnlockablesPushItemsToLUIByGroupName(groupName, luaVM);
	return LUI_RETURN_1;
}

// 1406C1770  "PurchaseItem" (controller, item)
luiReturnCount_e LUI_CoD_LuaCall_PurchaseItem(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	BG_UnlockablesPurchaseItem(controllerIndex, lua_tointeger(luaVM, 2), 1);
	return LUI_RETURN_0;
}

// 1406C1B20  "GetNumAttachments" (item)
luiReturnCount_e LUI_CoD_LuaCall_GetNumAttachments(lua_State *luaVM)
{
	const itemInfo_t *item = LUI_GetItemInfo(lua_tointeger(luaVM, 1));
	lua_pushnumber(luaVM, (float)(item ? item->numAttachments[0] : 0));
	return LUI_RETURN_1;
}

// 1406C2470  "GetClassIndexFromName"
luiReturnCount_e LUI_CoD_LuaCall_GetClassIndexFromName(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)BG_UnlockablesGetClassIndexFromName(lua_tostring(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406C24C0  "GetNumWeaponOptions" (option group), with BG_GetWeaponOptionCountForGroup inlined
luiReturnCount_e LUI_CoD_LuaCall_GetNumWeaponOptions(lua_State *luaVM)
{
	const int group = lua_tointeger(luaVM, 1);
	lua_pushnumber(luaVM, (float)((unsigned int)group < 6 ? s_numweaponTableWeaponOptionsForGroup[group] : 0));
	return LUI_RETURN_1;
}

// 1406C2520  "ItemIndexValid": the index itself isn't checked (B0462)
luiReturnCount_e LUI_CoD_LuaCall_ItemIndexValid(lua_State *luaVM)
{
	const itemInfo_t &item = s_unlockableItems.itemTable[lua_tointeger(luaVM, 1)];
	lua_pushboolean(luaVM, item.isValid && !item.isNullItem);
	return LUI_RETURN_1;
}

// 1406C2840  "IsAttachmentNew" (controller, item, attachment)
luiReturnCount_e LUI_CoD_LuaCall_IsAttachmentNew(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int itemIndex = lua_tointeger(luaVM, 2);
	lua_pushboolean(luaVM, BG_UnlockablesIsAttachmentNew(controllerIndex, itemIndex, lua_tointeger(luaVM, 3)));
	return LUI_RETURN_1;
}

// 1406C2BF0  "IsWeaponOptionNew" (controller, item, option)
luiReturnCount_e LUI_CoD_LuaCall_IsWeaponOptionNew(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int itemIndex = lua_tointeger(luaVM, 2);
	lua_pushboolean(luaVM, BG_UnlockablesIsWeaponOptionNew(controllerIndex, itemIndex, lua_tointeger(luaVM, 3)));
	return LUI_RETURN_1;
}

// 1406C4BD0  "GetUsedAllocation" (controller, class)
luiReturnCount_e LUI_CoD_LuaCall_GetUsedAllocation(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const loadoutClass_t customClass = (loadoutClass_t)lua_tointeger(luaVM, 2);
	const CACRoot cacRoot = BG_UnlockablesGetLocalCACRoot(controllerIndex, customClass);
	lua_pushnumber(luaVM, (float)BG_UnlockablesGetUsedAllocation(cacRoot, customClass));
	return LUI_RETURN_1;
}

// 1406C9110  "PermanentlyUnlockItem" (controller, item)
luiReturnCount_e LUI_CoD_LuaCall_PermanentlyUnlockItem(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	BG_UnlockablesPermanentlyUnlockItem(controllerIndex, lua_tointeger(luaVM, 2));
	return LUI_RETURN_0;
}

// 1406C9150  "GetCustomClassCount"
luiReturnCount_e LUI_CoD_LuaCall_GetCustomClassCount(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)BG_UnlockablesGetCustomClassCount(LUI_ToController(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406CAC60  "GetItemSortKey" (item)
luiReturnCount_e LUI_CoD_LuaCall_GetItemSortKey(lua_State *luaVM)
{
	const itemInfo_t *item = LUI_GetItemInfo(lua_tointeger(luaVM, 1));
	lua_pushnumber(luaVM, (float)(item ? item->sortKey : -1));
	return LUI_RETURN_1;
}

// 1406BD710  "GetDefaultClassName" (default class): their names come after the ten custom ones'
luiReturnCount_e LUI_CoD_LuaCall_GetDefaultClassName(lua_State *luaVM)
{
	lua_pushstring(luaVM, s_defaultClassNames[lua_tointeger(luaVM, 1) + 10]);
	return LUI_RETURN_1;
}

// 1406CCA60  "GetEmblemBackgroundId"
luiReturnCount_e LUI_CoD_LuaCall_GetEmblemBackgroundId(lua_State *luaVM)
{
	lua_pushnumber(luaVM, (float)s_backgroundID);
	return LUI_RETURN_1;
}

// 1406CBCF0  "GetClanTagFeatureCount": an argument that is a number is read, for nothing
luiReturnCount_e LUI_CoD_LuaCall_GetClanTagFeatureCount(lua_State *luaVM)
{
	if (lua_isnumber(luaVM, 1))
		lua_tointeger(luaVM, 1);
	lua_pushnumber(luaVM, (float)s_unlockableItems.numClanTagFeatures);
	return LUI_RETURN_1;
}

// 1406D3FB0  "GetCurrentClassSetIndex" (controller): nothing while class sets are off
luiReturnCount_e LUI_CoD_LuaCall_GetCurrentClassSetIndex(lua_State *luaVM)
{
	if (!Store_DvarGetBool(tu8_useClassSets))
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, (float)BG_UnlockablesGetCurrentClassSetIndex(LUI_ToController(luaVM, 1)));
	return LUI_RETURN_1;
}

// 1406D4030  "SetCurrentClassSetIndex" (controller, class set)
luiReturnCount_e LUI_CoD_LuaCall_SetCurrentClassSetIndex(lua_State *luaVM)
{
	if (Store_DvarGetBool(tu8_useClassSets))
	{
		const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
		BG_UnlockablesSetCurrentClassSetIndex(controllerIndex, lua_tointeger(luaVM, 2));
	}
	return LUI_RETURN_0;
}

// 1406D1CA0  "GetGametypeSettings", with Com_GametypeSettings_PushDDLUserData inlined
luiReturnCount_e LUI_CoD_LuaCall_GetGametypeSettings(lua_State *luaVM)
{
	struct DDLUserData  // name made up
	{
		ddlState_t state;
		int bufferSize;
		unsigned char *buffer;
	};
	static_assert(sizeof(DDLUserData) == 0x30, "DDLUserData");
	DDLUserData *userData = static_cast<DDLUserData *>(lua_newuserdata(luaVM, sizeof(DDLUserData)));
	userData->buffer = s_currentGametypeSettings;
	userData->bufferSize = 0xC00;
	DDL_Reset(&userData->state, s_gametypeSettingsDDL);
	lua_getfield(luaVM, LUA_REGISTRYINDEX, "ddlParentMetatable");
	lua_setmetatable(luaVM, -2);
	return LUI_RETURN_1;
}

// 1406D1DF0  "SetGametypeSetting" (setting, value)
luiReturnCount_e LUI_CoD_LuaCall_SetGametypeSetting(lua_State *luaVM)
{
	const char *setting = lua_tostring(luaVM, 1);
	const int type = Com_GametypeSettings_GetDDLMemberTypeForSetting(setting);
	if (type != -1)
	{
		if (type == DDL_FLOAT_TYPE || type == DDL_FIXEDPOINT_TYPE)
			Com_GametypeSettings_SetFloat(setting, lua_tonumber(luaVM, 2));
		else
			Com_GametypeSettings_SetUInt(setting, lua_tointeger(luaVM, 2));
	}
	return LUI_RETURN_0;
}

// 1406D1E60  "AreGametypeSettingsDirty"
luiReturnCount_e LUI_CoD_LuaCall_AreGametypeSettingsDirty(lua_State *luaVM)
{
	enum { DDL_BUFFER_FLAGS = 8, DDL_BUFFER_CHANGED = 1 };  // names made up: a DDL buffer's header, as in the stats'
	lua_pushboolean(luaVM, s_currentGametypeSettings[DDL_BUFFER_FLAGS] & DDL_BUFFER_CHANGED);
	return LUI_RETURN_1;
}

// 1406D21B0  "BeginEditingPresetClass" (team)
luiReturnCount_e LUI_CoD_LuaCall_BeginEditingPresetClass(lua_State *luaVM)
{
	s_currentPresetClassTeam = lua_tointeger(luaVM, 1);
	return LUI_RETURN_0;
}

// 1406D21D0  "StopEditingPresetClass"
luiReturnCount_e LUI_CoD_LuaCall_StopEditingPresetClass(lua_State *)
{
	s_currentPresetClassTeam = TEAM_NUM_TEAMS;
	return LUI_RETURN_0;
}

// 1406D22F0  "IsItemIndexRestricted" (item, whether)
luiReturnCount_e LUI_CoD_LuaCall_IsItemIndexRestricted(lua_State *luaVM)
{
	const int itemIndex = lua_tointeger(luaVM, 1);
	const bool ignoreGametype = lua_gettop(luaVM) >= 2 && lua_toboolean(luaVM, 2);
	lua_pushboolean(luaVM, Com_GametypeSettings_IsItemIndexRestricted(itemIndex, ignoreGametype));
	return LUI_RETURN_1;
}

// 1406D2360  "IsAttachmentIndexRestricted" (attachment, whether)
luiReturnCount_e LUI_CoD_LuaCall_IsAttachmentIndexRestricted(lua_State *luaVM)
{
	const int attachmentIndex = lua_tointeger(luaVM, 1);
	const bool ignoreGametype = lua_gettop(luaVM) >= 2 && lua_toboolean(luaVM, 2);
	lua_pushboolean(luaVM, Com_GametypeSettings_IsAttachmentIndexRestricted(attachmentIndex, ignoreGametype));
	return LUI_RETURN_1;
}

// 1406D23D0  "SetItemIndexRestricted" (item, whether)
luiReturnCount_e LUI_CoD_LuaCall_SetItemIndexRestricted(lua_State *luaVM)
{
	const int itemIndex = lua_tointeger(luaVM, 1);
	Com_GametypeSettings_SetItemIndexRestricted(itemIndex, lua_toboolean(luaVM, 2) != 0);
	return LUI_RETURN_0;
}

// 1406D2410  "SetAttachmentIndexRestricted" (attachment, whether)
luiReturnCount_e LUI_CoD_LuaCall_SetAttachmentIndexRestricted(lua_State *luaVM)
{
	const int attachmentIndex = lua_tointeger(luaVM, 1);
	Com_GametypeSettings_SetAttachmentIndexRestricted(attachmentIndex, lua_toboolean(luaVM, 2) != 0);
	return LUI_RETURN_0;
}

// 1406C04C0  "WeaponGroupHasNewItem" (controller, group, a third name or none)
luiReturnCount_e LUI_CoD_LuaCall_WeaponGroupHasNewItem(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const char *groupName = lua_tostring(luaVM, 2);
	const char *unknown = nullptr;
	if (lua_gettop(luaVM) == 3)
		unknown = lua_tostring(luaVM, 3);
	lua_pushboolean(luaVM, BG_UnlockablesIsItemGroupNew(controllerIndex, groupName, unknown));
	return LUI_RETURN_1;
}

// 1406C05C0  "GetLoadoutSlotForItem" (item)
luiReturnCount_e LUI_CoD_LuaCall_GetLoadoutSlotForItem(lua_State *luaVM)
{
	const itemInfo_t *item = LUI_GetItemInfo(lua_tointeger(luaVM, 1));
	if (!item || item->loadoutSlot == -1)
		return LUI_RETURN_0;
	lua_pushstring(luaVM, (unsigned int)item->loadoutSlot < LOADOUTSLOT_COUNT ? s_loadoutNames[item->loadoutSlot] : nullptr);
	return LUI_RETURN_1;
}

// 1406C07E0  "GetMaxAmmoForItem" (item)
luiReturnCount_e LUI_CoD_LuaCall_GetMaxAmmoForItem(lua_State *luaVM)
{
	const char *itemRef = BG_UnlockablesGetColStringForItemIndex(lua_tointeger(luaVM, 1), 4);
	const Weapon weapon = BG_GetWeaponForName(va("%s%s", itemRef, "_mp"), 0);
	const WeaponDef *weapDef = bg_weaponVariantDefs[weapon.weaponIdx]->weapDef;
	if (!weapDef)
		return LUI_RETURN_0;
	lua_pushnumber(luaVM, (float)weapDef->iMaxAmmo);
	return LUI_RETURN_1;
}

// 1406C23D0  "GetItemAttachment" (item, attachment's place)
luiReturnCount_e LUI_CoD_LuaCall_GetItemAttachment(lua_State *luaVM)
{
	const itemInfo_t *item = LUI_GetItemInfo(lua_tointeger(luaVM, 1));
	const int attachmentNum = lua_tointeger(luaVM, 2);
	int attachment = 0;
	if (item && attachmentNum > 0 && attachmentNum < item->numAttachments[0])
		attachment = item->attachments[attachmentNum];
	lua_pushnumber(luaVM, (float)attachment);
	return LUI_RETURN_1;
}

// The gun level that unlocks an item's attachment (the place isn't checked)
static inline const gunLevelRow_t *LUI_GetAttachmentLevelRow(int itemIndex, int attachmentNum)  // name made up
{
	const itemInfo_t *item = LUI_GetItemInfo(itemIndex);
	if (!item || !item->attachments[attachmentNum])
		return nullptr;
	return &s_unlockableItems.gunLevelRows[item->gunLevelIndex[attachmentNum]];
}

// 1406C41A0  "GetItemAttachmentXP" (item, attachment's place)
luiReturnCount_e LUI_CoD_LuaCall_GetItemAttachmentXP(lua_State *luaVM)
{
	const int itemIndex = lua_tointeger(luaVM, 1);
	const gunLevelRow_t *row = LUI_GetAttachmentLevelRow(itemIndex, lua_tointeger(luaVM, 2));
	lua_pushnumber(luaVM, (float)(row ? row->targetXP : 0));
	return LUI_RETURN_1;
}

// 1406C4240  "GetItemAttachmentRank" (item, attachment's place)
luiReturnCount_e LUI_CoD_LuaCall_GetItemAttachmentRank(lua_State *luaVM)
{
	const int itemIndex = lua_tointeger(luaVM, 1);
	const gunLevelRow_t *row = LUI_GetAttachmentLevelRow(itemIndex, lua_tointeger(luaVM, 2));
	lua_pushnumber(luaVM, (float)(row ? row->rankID : 0));
	return LUI_RETURN_1;
}

// 1406C42E0  "GetItemAttachmentReward" (item, attachment's place)
luiReturnCount_e LUI_CoD_LuaCall_GetItemAttachmentReward(lua_State *luaVM)
{
	const int itemIndex = lua_tointeger(luaVM, 1);
	const gunLevelRow_t *row = LUI_GetAttachmentLevelRow(itemIndex, lua_tointeger(luaVM, 2));
	lua_pushnumber(luaVM, (float)(row ? row->rewardXP : 0));
	return LUI_RETURN_1;
}

// 1406C4A90  "IsBonusCardInSet" (set, a bit each card; card)
luiReturnCount_e LUI_CoD_LuaCall_IsBonusCardInSet(lua_State *luaVM)
{
	const int cardSet = lua_tointeger(luaVM, 1);
	const char *cardRef = lua_tostring(luaVM, 2);
	bool inSet = false;
	if (cardSet > 0 && cardRef && *cardRef)
	{
		const int itemIndex = BG_UnlockablesGetItemIndexFromRef(cardRef);
		if (itemIndex != -1)
		{
			const int card = s_unlockableItems.itemTable[itemIndex].loadoutSlot - LOADOUTSLOT_BONUSCARD1;
			inSet = (unsigned int)card < BONUS_CARD_COUNT && (cardSet >> card & 1);
		}
	}
	lua_pushboolean(luaVM, inSet);
	return LUI_RETURN_1;
}

// 1406C4B20  "GetCardSet" (controller, class): a bit for each of the three cards' slots with one
luiReturnCount_e LUI_CoD_LuaCall_GetCardSet(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const loadoutClass_t customClass = (loadoutClass_t)lua_tointeger(luaVM, 2);
	unsigned int cardSet = 0;
	for (int slot = LOADOUTSLOT_BONUSCARD1; slot < LOADOUTSLOT_BONUSCARD1 + BONUS_CARD_COUNT; ++slot)
	{
		if (BG_UnlockablesGetLocalEquippedItemInSlot(controllerIndex, customClass, s_loadoutNames[slot]) > 0)
			cardSet |= 1u << (slot - LOADOUTSLOT_BONUSCARD1);
	}
	lua_pushnumber(luaVM, (float)(int)cardSet);
	return LUI_RETURN_1;
}

// 1406CBC50  "GetItemGroupName" (item)
luiReturnCount_e LUI_CoD_LuaCall_GetItemGroupName(lua_State *luaVM)
{
	const itemInfo_t *item = LUI_GetItemInfo(lua_tointeger(luaVM, 1));
	lua_pushstring(luaVM, item && (unsigned int)item->group < ITEMGROUP_COUNT ? s_itemGroupNames[item->group] : nullptr);
	return LUI_RETURN_1;
}

// 1406C2AB0  "IsAnyEmblemIconNew" (controller)
luiReturnCount_e LUI_CoD_LuaCall_IsAnyEmblemIconNew(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int count = s_emblemSet->iconCount;
	bool isNew = false;
	for (short i = 0; i < count && !isNew; ++i)
		isNew = BG_EmblemsIsIconNew(controllerIndex, i);
	lua_pushboolean(luaVM, isNew);
	return LUI_RETURN_1;
}

// 1406C2B50  "IsAnyEmblemBackgroundNew" (controller)
luiReturnCount_e LUI_CoD_LuaCall_IsAnyEmblemBackgroundNew(lua_State *luaVM)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const int count = s_emblemSet->backgroundLookupCount;
	bool isNew = false;
	for (short i = 0; i < count && !isNew; ++i)
		isNew = BG_EmblemsIsBackgroundNew(controllerIndex, i);
	lua_pushboolean(luaVM, isNew);
	return LUI_RETURN_1;
}

// 1406C8590  "GetBackingImageNameById" (background): its material's name, the material's first field
luiReturnCount_e LUI_CoD_LuaCall_GetBackingImageNameById(lua_State *luaVM)
{
	const short index = (short)lua_tointeger(luaVM, 1);
	const void *material = s_defaultEmblemBackgroundMaterial;
	if (index >= 0 && index < s_emblemSet->backgroundCount)
		material = s_emblemSet->backgrounds[index].material;
	lua_pushstring(luaVM, *static_cast<const char *const *>(material));
	return LUI_RETURN_1;
}

// 1406C4A00: the two functions below (class, card)
luiReturnCount_e BonusCardAction(lua_State *luaVM, bool equip)
{
	const ControllerIndex_t controllerIndex = LUI_ToController(luaVM, 1);
	const loadoutClass_t customClass = (loadoutClass_t)lua_tointeger(luaVM, 2);
	BG_UnlockablesSetBonusCard(controllerIndex, customClass, lua_tostring(luaVM, 3), equip);
	return LUI_RETURN_1;
}

// 1406C4A70  "EquipBonusCard" (controller, class, card)
luiReturnCount_e LUI_CoD_LuaCall_EquipBonusCard(lua_State *luaVM)
{
	return BonusCardAction(luaVM, true);
}

// 1406C4A80  "UnequipBonusCard" (controller, class, card)
luiReturnCount_e LUI_CoD_LuaCall_UnequipBonusCard(lua_State *luaVM)
{
	return BonusCardAction(luaVM, false);
}

// 1406C03C0  "AreAllItemsFree" ("AreAllItemsUnlocked" is the same code), with BG_UnlockablesAllItemsFree inlined
luiReturnCount_e LUI_CoD_LuaCall_AreAllItemsFree(lua_State *luaVM)
{
	bool free;
	if (Com_GameMode_IsMode(GAMEMODE_LEAGUE_MATCH))
		free = true;
	else if (Com_SessionMode_IsMode(SESSIONMODE_ONLINE) && !Com_SessionMode_IsMode(SESSIONMODE_PRIVATE))
		free = false;
	else if (Com_GameMode_IsMode(GAMEMODE_LOCAL_SPLITSCREEN) || Com_SessionMode_IsMode(SESSIONMODE_SYSTEMLINK))
		free = true;
	else
		free = Com_SessionMode_IsMode(SESSIONMODE_ONLINE) && !Com_GameMode_IsMode(GAMEMODE_THEATER);
	lua_pushboolean(luaVM, free);
	return LUI_RETURN_1;
}

// 1406C0720  "HasDLCForItem" (controller, the primary one without; item)
luiReturnCount_e LUI_CoD_LuaCall_HasDLCForItem(lua_State *luaVM)
{
	const ClientGameState &primary = clientGameStates[primaryLocalClient];
	ControllerIndex_t controllerIndex =
	    primary.localClientNum == primaryLocalClient ? primary.controllerIndex : (ControllerIndex_t)-1;
	if (lua_isnumber(luaVM, 1))
		controllerIndex = LUI_ToController(luaVM, 1);
	lua_pushboolean(luaVM, BG_UnlockablesIsItemDLCAvailable(controllerIndex, lua_tointeger(luaVM, 2)));
	return LUI_RETURN_1;
}

// 1406C86F0  "GetIsEliteLockedForItemOption" (controller, option), with BG_GetWeaponOptionIsElite inlined
luiReturnCount_e LUI_CoD_LuaCall_GetIsEliteLockedForItemOption(lua_State *luaVM)
{
	const int option = lua_tointeger(luaVM, 2);
	int count = 0;
	for (int i = 0; i < 6; ++i)
		count += s_numweaponTableWeaponOptionsForGroup[i];
	lua_pushboolean(luaVM, option >= 0 && option < count && s_weaponTableWeaponOptions[option].isValid &&
	                           s_weaponTableWeaponOptions[option].values.isElite);
	return LUI_RETURN_1;
}

// 1406D1D20  "GetGametypeSetting" (setting, whether the game type's own)
luiReturnCount_e LUI_CoD_LuaCall_GetGametypeSetting(lua_State *luaVM)
{
	const char *setting = lua_tostring(luaVM, 1);
	const bool getDefault = lua_gettop(luaVM) >= 2 && lua_toboolean(luaVM, 2);
	const int type = Com_GametypeSettings_GetDDLMemberTypeForSetting(setting);
	if (type == -1)
		return LUI_RETURN_0;
	if (type == DDL_FLOAT_TYPE || type == DDL_FIXEDPOINT_TYPE)
		lua_pushnumber(luaVM, Com_GametypeSettings_GetFloat(setting, getDefault));
	else
		lua_pushnumber(luaVM, (float)(int)Com_GametypeSettings_GetUInt(setting, getDefault));
	return LUI_RETURN_1;
}

// What the emblem editor's functions begin with: a table nobody fills in, and a controller nobody uses
static inline void LUI_StartEmblemFunction(lua_State *luaVM)  // name made up
{
	lua_createtable(luaVM, 0, 0);
	if (lua_isnumber(luaVM, 1))
		lua_tointeger(luaVM, 1);
}

// 1406CC4B0  "GetEmblemScaleMode"
luiReturnCount_e LUI_CoD_LuaCall_GetEmblemScaleMode(lua_State *luaVM)
{
	LUI_StartEmblemFunction(luaVM);
	lua_pushnumber(luaVM, (float)s_scaleMode);
	return LUI_RETURN_1;
}

// 1406CC560  "GetTotalUsedSlots"
luiReturnCount_e LUI_CoD_LuaCall_GetTotalUsedSlots(lua_State *luaVM)
{
	LUI_StartEmblemFunction(luaVM);
	lua_pushnumber(luaVM, (float)(s_totalRecentSavedColors + 1));
	return LUI_RETURN_1;
}

// 1406CC620  "IsEmblemEmpty"
luiReturnCount_e LUI_CoD_LuaCall_IsEmblemEmpty(lua_State *luaVM)
{
	LUI_StartEmblemFunction(luaVM);
	bool isEmpty = true;
	for (int i = 0; i < MAX_EMBLEM_LAYERS && isEmpty; ++i)
		isEmpty = s_emblem[i].icon == -1;
	lua_pushboolean(luaVM, isEmpty);
	return LUI_RETURN_1;
}

// 1406CC6F0  "GetUsedLayerCount"
luiReturnCount_e LUI_CoD_LuaCall_GetUsedLayerCount(lua_State *luaVM)
{
	LUI_StartEmblemFunction(luaVM);
	int count = 0;
	for (int i = 0; i < MAX_EMBLEM_LAYERS; ++i)
		count += s_emblem[i].icon != -1;
	lua_pushnumber(luaVM, (float)count);
	return LUI_RETURN_1;
}
}
#endif
