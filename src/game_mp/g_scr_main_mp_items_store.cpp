// game_mp/g_scr_main_mp.cpp: item references, attachment names and world models.
#ifdef T6_STORE
#include "game/g_script_args_store.h"
#include "game_mp/g_script_item_store.h"
#include "bgame/bg_weapons_attachment_store.h"
#include "xanim/xmodel_store.h"

int BG_UnlockablesGetDefaultClassSlotIndexFromName(const char *className, const char *slotName);
static_assert(__builtin_offsetof(itemInfo_t, numAttachments) == 0x34, "itemInfo_t.numAttachments");
static_assert(__builtin_offsetof(itemInfo_t, attachments) == 0x3A, "itemInfo_t.attachments");

// 006152F0  g_scr_main_mp.cpp:1240 (1402D02B0)
void Scr_GetWeaponStowedModel()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	const WeaponDef *def = BG_GetWeaponDef(weapon);
	Scr_AddBool(SCRIPTINSTANCE_SERVER, !isWeaponNone(weapon) && def->worldModel[1] &&
	            def->weapClass != WEAPCLASS_GRENADE && def->weapClass != WEAPCLASS_KILLSTREAK_ALT_STORED_WEAPON);
}

// 00615380  g_scr_main_mp.cpp:1267 (1402D03B0)
void Scr_GetWeaponModel()
{
	Weapon weapon = G_GetWeaponForName(Scr_GetString(SCRIPTINSTANCE_SERVER, 0));
	const XModel *model = nullptr;
	if (!isWeaponNone(weapon))
	{
		unsigned index = 0;
		if (Scr_GetNumParam(SCRIPTINSTANCE_SERVER) == 2)
		{
			index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
			if (index > 255 || !BG_GetWeaponDef(weapon)->worldModel[index])
				index = 0;
		}
		model = BG_GetWeaponDef(weapon)->worldModel[index];
	}
	Scr_AddString(SCRIPTINSTANCE_SERVER, model ? model->name : "");
}

// 006248E0  g_scr_main_mp.cpp:12203 (1402E7540)
void GScr_GetRefFromItemIndex()
{
	int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	const char *ref = BG_UnlockablesGetColStringForItemIndex(index, 4);
	Scr_AddString(SCRIPTINSTANCE_SERVER, ref && *ref ? ref : "");
}

// 00624920  g_scr_main_mp.cpp:12233 (1402E75D0)
void GScr_GetItemGroupFromItemIndex()
{
	const itemInfo_t *item = BG_UnlockablesGetItemInfo(Scr_GetInt(SCRIPTINSTANCE_SERVER, 0));
	const char *group = nullptr;
	if (item && static_cast<unsigned>(item->group) < ITEMGROUP_COUNT)
		group = s_itemGroupNames[item->group];
	Scr_AddString(SCRIPTINSTANCE_SERVER, group && *group ? group : "");
}

// 006258D0  g_scr_main_mp.cpp:13314 (1402E8EE0)
void GScr_GetItemAttachment()
{
	int index = Scr_GetInt(SCRIPTINSTANCE_SERVER, 0);
	int number = Scr_GetInt(SCRIPTINSTANCE_SERVER, 1);
	const itemInfo_t *item = BG_UnlockablesGetItemInfo(index);
	int attachment = 0;
	if (item && number > 0 && number < item->numAttachments[0])
		attachment = item->attachments[number];
	Scr_AddString(SCRIPTINSTANCE_SERVER, BG_GetAttachmentName(attachment));
}

// 00625950  g_scr_main_mp.cpp:13353 (1402E9060)
void GScr_GetDefaultClassSlot()
{
	const char *className = Scr_GetString(SCRIPTINSTANCE_SERVER, 0);
	const char *slotName = Scr_GetString(SCRIPTINSTANCE_SERVER, 1);
	int index = BG_UnlockablesGetDefaultClassSlotIndexFromName(className, slotName);
	Scr_AddString(SCRIPTINSTANCE_SERVER, BG_UnlockablesGetColStringForItemIndex(index, 4));
}
#endif
