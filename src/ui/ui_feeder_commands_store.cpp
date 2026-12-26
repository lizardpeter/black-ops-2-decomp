// ui/ui_shared.cpp: script commands dispatched with the current item on the command stack.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include <stdlib.h>
#include "universal/q_shared.h"
#include "qcommon/threads.h"
#include "ui/ui_shared.h"

void UI_AddToFeeder(itemDef_s *, const char *, int, const char *[]);
void UI_AddToFeederExtended(itemDef_s *, const char *, const char *, bool, int, const char *[]);
void UI_ClearFeeder(UIContextIndex_t, itemDef_s *, bool);
void UI_RaiseFeederEvent(LocalClientNum_t, itemDef_s *, const char *);
void UI_PlaySound(LocalClientNum_t, const char *);

static itemDef_s *Cmd_ItemDef()
{
	const CmdArgs *args = static_cast<const CmdArgs *>(Sys_GetValue(4));
	return args->itemDef[args->nesting];
}

// 0072D6E0  ui/ui_shared.cpp:4538 (14041F880)
void UI_MoveFeeder_f()
{
	itemDef_s *item = Cmd_ItemDef();
	if (!item || Cmd_Argc() == 1)
		return;
	if (Cmd_Argc() > 2)
	{
		item = Menu_FindItemByName(item->parent, Cmd_Argv(2));
		if (!item)
			return;
	}
	listBoxDef_s *list = Item_GetListBoxDef(item);
	if (!list)
		return;
	const UIContextIndex_t index = Com_LocalClient_GetUIContextIndex(LOCAL_CLIENT_0);
	const int count = UI_FeederCount(LOCAL_CLIENT_0, index, list->special, list);
	const int scrollmax = Item_ListBox_MaxScroll(LOCAL_CLIENT_0, index, item);
	const int view = Item_ListBox_Viewmax(LOCAL_CLIENT_0, index, item);
	const int last = count > 0 ? count - 1 : 0;
	if (!I_stricmp(Cmd_Argv(1), "top"))
	{
		list->startPos[index] = 0;
		if (!list->notselectable)
		{
			list->cursorPos[index] = 0;
			UI_FeederSelection(LOCAL_CLIENT_0, index, list->special, 0);
		}
		return;
	}
	if (!I_stricmp(Cmd_Argv(1), "bottom"))
	{
		if (list->notselectable)
			list->startPos[index] = scrollmax;
		else
			Item_ListBox_SetCursorPos(LOCAL_CLIENT_0, index, item, scrollmax, view, last);
		return;
	}
	if (list->notselectable)
		return;
	int row = atoi(Cmd_Argv(1));
	if (row < 0 || row > last)
		row = 0;
	const int half = view / 2;
	if (count < view || row <= half)
		list->startPos[index] = 0;
	else
		list->startPos[index] = row < count - half ? row - half : count - view;
	list->cursorPos[index] = row;
	Item_ListBox_SetCursorPos(LOCAL_CLIENT_0, index, item, scrollmax, view, row);
}

// 00722690  ui/ui_shared.cpp:4627 (14041FC50)
void UI_AddToFeeder_f()
{
	if (Cmd_Argc() < 3)
		return;
	const char *args[10];  // B1315: the original assumes at most ten cell arguments.
	int count = 0;
	for (int i = 2; i < Cmd_Argc(); ++i)
		args[count++] = Cmd_Argv(i);
	UI_AddToFeeder(Cmd_ItemDef(), Cmd_Argv(1), count, args);
}

// 00722710  ui/ui_shared.cpp:4647 (14041FCF0)
void UI_AddToFeederExtended_f()
{
	if (Cmd_Argc() < 5)
		return;
	const char *args[10];  // B1315
	int count = 0;
	for (int i = 4; i < Cmd_Argc(); ++i)
		args[count++] = Cmd_Argv(i);
	const bool disabled = atoi(Cmd_Argv(3)) != 0;
	UI_AddToFeederExtended(Cmd_ItemDef(), Cmd_Argv(1), Cmd_Argv(2), disabled, count, args);
}

// 007227B0  ui/ui_shared.cpp:4672 (14041FE20)
void UI_ClearFeeder_f()
{
	if (Cmd_Argc() == 1)
		UI_ClearFeeder(Com_LocalClient_GetUIContextIndex(LOCAL_CLIENT_0), Cmd_ItemDef(), true);
}

// 00722820  ui/ui_shared.cpp:4685 (14041FE70)
void UI_ClearFeederWithoutResetCursor_f()
{
	if (Cmd_Argc() == 1)
		UI_ClearFeeder(Com_LocalClient_GetUIContextIndex(LOCAL_CLIENT_0), Cmd_ItemDef(), false);
}

// 00722890  ui/ui_shared.cpp:4698 (14041FEC0)
void UI_RaiseFeederEvent_f()
{
	if (Cmd_Argc() == 1 || Cmd_Argc() == 2)
		UI_RaiseFeederEvent(LOCAL_CLIENT_0, Cmd_ItemDef(), Cmd_Argv(1));
}

// 00722910  ui/ui_shared.cpp:4759 (140420050), with 0070C200 UI_ChangeRowStatus inlined.
void UI_ChangeRowStatus_f()
{
	if (Cmd_Argc() != 4)
		return;
	const int status = atoi(Cmd_Argv(3));
	const int name = atoi(Cmd_Argv(2));
	itemDef_s *feeder = Menu_GetMatchingItemByNumber(Cmd_ItemDef()->parent, 0, "dynamic_menu_feeder");
	listBoxDef_s *list = Item_GetListBoxDef(feeder);
	for (int i = 0; i < list->rowCount; ++i)
	{
		if (list->rows[i].name == name)
		{
			list->rows[i].status = status;
			return;
		}
	}
}

// 007283D0  ui/ui_shared.cpp:4769 (140420190)
void UI_PlaySound_f()
{
	UI_PlaySound(LOCAL_CLIENT_0, Cmd_Argv(1));
}
#endif
