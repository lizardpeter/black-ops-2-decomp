// universal/com_expressions_eval.cpp, Store build: the evaluator and the menu expressions' functions.
//
// Each function takes its arguments off the operand stack and pushes one result. Compared with the server, the traces
// (uiscript_debug) and asserts are gone.
#define T6_SOURCE "universal/com_expressions_eval.cpp"
#ifdef T6_STORE
#include "universal/com_expressions_eval_store.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "bgame/bg_unlockables_store.h"
#include "bgame/bg_weapons_attachment_store.h"
#include "cgame_mp/cg_local_mp.h"
#include "client_mp/party.h"
#include "universal/com_stringtable_store.h"
#include "win32/win_shared.h"

// ui/ui_localvars.h
struct UILocalVar
{
	int type;  // UILocalVarType
	const char *name;
	union
	{
		int integer;
		float value;
		const char *string;
	} u;
};
struct UILocalVarContext
{
	UILocalVar table[256];
};
static_assert(sizeof(UILocalVarContext) == 0x1800, "UILocalVarContext (x64)");

// ui/ui_main.h
struct ConversionArguments
{
	int argCount;
	const char *args[9];
};
static_assert(sizeof(ConversionArguments) == 0x50, "ConversionArguments (x64)");

ControllerIndex_t Com_LocalClient_GetControllerIndex(LocalClientNum_t localClientNum);
extern char store_143052692[32];  // the first live user record's name, each 0x1170 bytes on: see GetSelfGamertag
extern "C" unsigned int store_143ED8224;  // the game mode bits Com_GameMode_IsMode tests
extern "C" int _snprintf(char *buffer, size_t count, const char *format, ...);

T6_STATIC const ExpressionStatement *s_currentStatement T6_AT("", "s_currentStatement");
T6_STATIC int s_indexToFunctionMap[] T6_AT("", "s_indexToFunctionMap");
T6_STATIC char s_keyBindingString[512] T6_AT("GetKeyBinding", "resultString");
T6_STATIC char s_expressionResultString[2048] T6_AT("GetExpressionResultString", "resultString");
extern OperatorFunction rpnFunctions[];
extern int s_lastErrorOutputMS;
extern int s_countErrorOutput;
extern unsigned int holdrand __asm__("t6s@universal/com_math.cpp@@holdrand");
extern UILocalVarContext store_uiLocalVars;       // the menus' UiContext's localVars
extern unsigned long long store_recentlyUnlockedAttachments[][64];  // by controller and item, a bit per attachment
extern int store_timeRemainingSeconds;

bool UILocalVar_FindLocation(UILocalVarContext *context, const char *name, unsigned int *hash);
bool Con_IsValidGameMessageWindow(int windowIndex);  // client/cl_console.cpp
bool Con_IsGameMessageWindowActive(LocalClientNum_t localClientNum, int windowIndex);
int LiveStats_GetClanTagFeature(ControllerIndex_t controllerIndex);
const char *Clan_GetName(ControllerIndex_t controllerIndex);
const char *PartyUI_NameWithClan(int clanTagFeature, const char *clanName, const char *name);
const char *UI_SafeTranslateString(const char *reference);
void UI_ReplaceConversions(const char *sourceString, ConversionArguments *arguments, char *outputString,
                           int outputStringSize);
bool BG_UnlockablesIsClanTagFeaturePurchased(ControllerIndex_t controllerIndex, unsigned int featureIndex);
bool BG_UnlockablesIsItemDualWieldPurchased(ControllerIndex_t controllerIndex, int itemIndex);
int BG_UnlockablesGetLocalEquippedItemInSlot(ControllerIndex_t controllerIndex, loadoutClass_t customClass,
                                             const char *loadoutName);
int BG_UnlockablesGetDefaultClassSlotIndexFromName(const char *className, const char *slotName);
bool CG_ActionSlotIsUsable(LocalClientNum_t localClientNum, unsigned int slotIdx);
bool Menu_IsMenuOpenAndVisible(LocalClientNum_t localClientNum, const char *menuName);
int GetClassBonusInternal(LocalClientNum_t localClientNum, const StringTable *table, const char *className);
char *Demo_GetSegmentInformation(int index, const char *information);
int UI_GetKeyBindingLocalizedString(LocalClientNum_t localClientNum, const char *command, char *keys, int single);
const char *BG_EmblemsGetIconUnlockDesc(ControllerIndex_t controllerIndex, short id);
const char *BG_EmblemsGetBackgroundUnlockDesc(ControllerIndex_t controllerIndex, short id);
const char *UI_ToUpper(const char *text);
unsigned int LiveGroups_GetCount(const char *group);
int PartyClient_GetLargestSplitscreenMemberCount(PartyData_s *party);
int PartyClient_CountMembers(PartyData_s *party);

#define EXPRESSION(name) void name(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
EXPRESSION(GetMachineID);
EXPRESSION(lbGetCache);
EXPRESSION(FormatFloat);
EXPRESSION(Add64);
EXPRESSION(Sub64);
EXPRESSION(Mul64);
EXPRESSION(Div64);
EXPRESSION(GetCACItemIndex);
EXPRESSION(GetWeaponOptionUnlockPLevel);
EXPRESSION(GetClanTagAndName);
EXPRESSION(GameMode_IsMode);
EXPRESSION(GetTheaterFilmNotSelectedMessage);
EXPRESSION(GetBombTime);
EXPRESSION(RandomIntRange);
EXPRESSION(RPN_OP_NEGATE);
EXPRESSION(IsClanTagFeaturePurchased);
EXPRESSION(IsItemDualWieldPurchased);
EXPRESSION(GetActionSlotUsable);
EXPRESSION(GetWeaponOptionGroupIndex);
EXPRESSION(IsMenuOpen);
EXPRESSION(GetNumItemAttachmentsWithAttachPoint);
EXPRESSION(GetItemAttachment);
EXPRESSION(IsItemEquipped);
EXPRESSION(GetGameMessageWindowActive);
EXPRESSION(GetClassBonus);
EXPRESSION(MinValue);
EXPRESSION(MaxValue);
EXPRESSION(ApproxEquals);
EXPRESSION(GetDemoSegmentInformation);
EXPRESSION(GetKeyBinding);
EXPRESSION(RPN_OP_COMMA);
EXPRESSION(EmblemIconUnlockDesc);
EXPRESSION(EmblemBackgroundUnlockDesc);
EXPRESSION(GetTotalPlayersOnlineString);
EXPRESSION(ToUpper);
EXPRESSION(CanSwitchToLobby);
EXPRESSION(IsItemAttachmentRecentlyUnlocked);
EXPRESSION(TableLookupGetColumnValueForRow);
EXPRESSION(GetDefaultClassSlot);
bool Expression_ErrorOutputLimited();
const UILocalVar *GetLocalVar(LocalClientNum_t localClientNum, Operand *source);
bool EvaluateExpression(LocalClientNum_t localClientNum, itemDef_s *item, ExpressionStatement *statement, Operand *result);
const char *GetExpressionResultString(LocalClientNum_t localClientNum, itemDef_s *item, ExpressionStatement *statement);
const char *GetLocalizedTimeRemaining();

namespace
{
// Each function's own result, filled in and pushed
void AddIntToStack(OperandStack *dataStack, Operand *operandResult, int value)
{
	operandResult->dataType = VAL_INT;
	operandResult->internals.intVal = value;
	AddOperandToStack(dataStack, operandResult);
}
void AddStringToStack(OperandStack *dataStack, Operand *operandResult, const char *value)
{
	operandResult->dataType = VAL_STRING;
	operandResult->internals.string = value;
	AddOperandToStack(dataStack, operandResult);
}
void AddFloatToStack(OperandStack *dataStack, Operand *operandResult, float value)
{
	operandResult->dataType = VAL_FLOAT;
	operandResult->internals.floatVal = value;
	AddOperandToStack(dataStack, operandResult);
}

// CopyTempString (00742AB0), inlined
const char *CopyTempString(const char *string)
{
	char *buffer = GetTempString();
	StringCopyZ(buffer, string, 0x100);
	return buffer;
}

// BG_UnlockablesGetItemInfo and BG_UnlockablesGetItemAttachment (0095CAD0, bg_unlockable_items_mp.cpp), inlined. A
// negative index other than -1 isn't refused.
itemInfo_t *GetItemInfo(int itemIndex)
{
	if (itemIndex >= MAX_UNLOCKABLE_ITEMS || itemIndex == -1 || !s_unlockableItems.itemTable[itemIndex].isValid)
		return nullptr;
	return &s_unlockableItems.itemTable[itemIndex];
}
int GetAttachment(int itemIndex, int attachmentNum)
{
	const itemInfo_t *info = GetItemInfo(itemIndex);
	if (!info || attachmentNum <= 0 || attachmentNum >= info->numAttachments[0])
		return 0;
	return info->attachments[attachmentNum];
}

// ui_main.cpp's UI_FormatStringWithCommas (007113A0), inlined
void FormatStringWithCommas(char *outputString, unsigned long long value)
{
	int comma = 3;
	char *end = outputString;
	do
	{
		if (comma-- == 0)
		{
			*end++ = ',';
			comma = 2;
		}
		*end++ = (char)('0' + value % 10);
		value /= 10;
	} while (value);
	*end = 0;
	for (char *start = outputString; start < end; ++start)
	{
		const char c = *start;
		--end;
		*start = *end;
		*end = c;
	}
}
}  // namespace

// 00747860's and 00747950's first half (14045BC10; name made up, a part of each on the server): after 11 reports each
// within 5 seconds of the last, there are none until 5 seconds pass without one.
bool Expression_ErrorOutputLimited()
{
	const int now = Sys_Milliseconds();
	if (s_countErrorOutput > 10 && now - s_lastErrorOutputMS < 5000)
		return true;
	if (now - s_lastErrorOutputMS > 5000)
		s_countErrorOutput = 0;
	s_lastErrorOutputMS = now;
	++s_countErrorOutput;
	return false;
}

// 00747860  com_expressions_eval.cpp:11906 (14045BC90). The text is still made, but nothing prints it. It is written
// after the prefix with the whole buffer's size, so a long one can run past the buffer's end (as on the server).
void Expression_Error(const char *str, ...)
{
	char buf[1024];
	if (Expression_ErrorOutputLimited())
		return;
	if (s_currentStatement)
		_snprintf(buf, sizeof(buf), "^1Expression Error (%s:%d): ", s_currentStatement->filename, s_currentStatement->line);
	else
		_snprintf(buf, sizeof(buf), "^1Expression Error: ");
	va_list args;
	va_start(args, str);
	_vsnprintf(buf + (int)strlen(buf), sizeof(buf), str, args);
	va_end(args);
}

// 00747950  com_expressions_eval.cpp:11937 (14045BD80): as Expression_Error, but only while a statement runs
void Expression_Warn(const char *str, ...)
{
	char buf[1024];
	if (Expression_ErrorOutputLimited())
		return;
	_snprintf(buf, sizeof(buf), "^3Expression Warning (%s:%d): ", s_currentStatement->filename, s_currentStatement->line);
	va_list args;
	va_start(args, str);
	_vsnprintf(buf + (int)strlen(buf), sizeof(buf), str, args);
	va_end(args);
}

// 00747B80  com_expressions_eval.cpp:224 (14043D050)
bool GetOperandList(OperandStack *dataStack, OperandList *list)
{
	if (dataStack->numOperandLists < 1)
	{
		Expression_Error(" Invalid operation - missing parameter inside function or parenthesis\n");
		dataStack->numOperandLists = 1;
		*list = dataStack->stack[0];
		list->operandCount = 1;
		list->operands[0].dataType = VAL_INT;
		list->operands[0].internals.intVal = 0;
		return false;
	}
	*list = dataStack->stack[dataStack->numOperandLists - 1];
	--dataStack->numOperandLists;
	return true;
}

// 00748A30  com_expressions_eval.cpp:871 (14043E490): the types of precision and width; only the value's and the
// precision's are checked
void FormatFloat(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	GetOperandList(dataStack, &list);
	const char *result;
	if ((list.operandCount == 2 || list.operandCount == 3) && list.operands[0].dataType == VAL_FLOAT &&
	    list.operands[1].dataType == VAL_INT)
	{
		int width = 0;
		if (list.operandCount == 3)
			width = list.operands[2].internals.intVal;
		result = va("%*.*f", width, list.operands[1].internals.intVal, (double)list.operands[0].internals.floatVal);
	}
	else
	{
		Expression_Error("Usage: FormatFloat( value, precision, width ). Value should be a float and precision and width "
		                 "should be an int. Width is optional\n");
		result = "";
	}
	AddStringToStack(dataStack, &operandResult, result);
}

// 00748B10  com_expressions_eval.cpp:904 (14043E570; UILocalVar_Find inlined)
const UILocalVar *GetLocalVar(LocalClientNum_t, Operand *source)
{
	unsigned int hash;
	if (source->dataType != VAL_STRING)
	{
		Expression_Error("Must use a string as the name of a localVar, not a %s\n", GetNameForValueType(source->dataType));
		return nullptr;
	}
	if (!UILocalVar_FindLocation(&store_uiLocalVars, source->internals.string, &hash))
		return nullptr;
	return &store_uiLocalVars.table[hash];
}

// 0074C7C0  com_expressions_eval.cpp:2305 (140442430)
void IsClanTagFeaturePurchased(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	Operand source;
	GetOperand(dataStack, &source);
	const int feature = GetSourceInt(&source);
	AddIntToStack(dataStack, &operandResult, BG_UnlockablesIsClanTagFeaturePurchased(Com_LocalClient_GetControllerIndex(localClientNum),
	                                                                 (unsigned int)feature));
}

// 0074CB10  com_expressions_eval.cpp:2360 (140442800)
void IsItemDualWieldPurchased(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	Operand source;
	GetOperand(dataStack, &source);
	const int itemIndex = GetSourceInt(&source);
	AddIntToStack(dataStack, &operandResult, BG_UnlockablesIsItemDualWieldPurchased(Com_LocalClient_GetControllerIndex(localClientNum),
	                                                                itemIndex));
}

// 0074D860  com_expressions_eval.cpp:2579 (140443910; BG_GetWeaponOptionNumFromIndexAndGroup 00972440 inlined): a
// negative index isn't refused
void GetWeaponOptionGroupIndex(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	extern int s_numweaponTableWeaponOptionsForGroup[WEAPONOPTION_GROUP_COUNT]
		__asm__("t6s@bgame/bg_weapons_attachment.cpp@@s_numweaponTableWeaponOptionsForGroup");
	extern int s_weaponOptionListForGroup[WEAPONOPTION_GROUP_COUNT][MAX_WEAPON_OPTIONS]
		__asm__("t6s@bgame/bg_weapons_attachment.cpp@@s_weaponOptionListForGroup");
	OperandList list;
	GetOperandList(dataStack, &list);
	int result = 0;
	if (list.operandCount == 2)
	{
		const int index = GetSourceInt(&list.operands[0]);
		const int group = GetSourceInt(&list.operands[1]);
		const int count = (unsigned int)group < WEAPONOPTION_GROUP_COUNT ? s_numweaponTableWeaponOptionsForGroup[group] : 0;
		result = index < count ? s_weaponOptionListForGroup[group][index] : -1;
	}
	else
	{
		Expression_Error("Expected 2 parameters to GetWeaponOptionGroupIndex()\n");
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 00743090  com_expressions_eval.cpp:2795 (140444360): the time left, in its two to four largest units. The Store's
// reads the seconds left from a variable; the minutes and seconds under an hour or a day are lost: 3725 seconds are
// "1, 0, 125" and not "1, 2, 5" (as on the server).
const char *GetLocalizedTimeRemaining()
{
	int seconds = store_timeRemainingSeconds;
	int days = 0;
	int hours = 0;
	int minutes = 0;
	if (seconds > 86400)
	{
		days = seconds / 86400;
		seconds -= days * 86400;
	}
	else if (seconds > 3600)
	{
		hours = seconds / 3600;
		seconds -= hours * 3600;
	}
	else if (seconds > 60)
	{
		minutes = seconds / 60;
		seconds -= minutes * 60;
	}
	char output[64];
	ConversionArguments convArgs;
	const char *reference;
	convArgs.argCount = 0;
	memset(output, 0, sizeof(output));
	if (days > 0)
	{
		convArgs.args[convArgs.argCount++] = va("%d", days);
		convArgs.args[convArgs.argCount++] = va("%d", hours);
		convArgs.args[convArgs.argCount++] = va("%d", minutes);
		convArgs.args[convArgs.argCount++] = va("%d", seconds);
		reference = "MENU_TIMEREMAINING_DHMS";
	}
	else if (hours > 0)
	{
		convArgs.args[convArgs.argCount++] = va("%d", hours);
		convArgs.args[convArgs.argCount++] = va("%d", minutes);
		convArgs.args[convArgs.argCount++] = va("%d", seconds);
		reference = "MENU_TIMEREMAINING_HMS";
	}
	else if (minutes > 0)
	{
		convArgs.args[convArgs.argCount++] = va("%d", minutes);
		convArgs.args[convArgs.argCount++] = va("%d", seconds);
		reference = "MENU_TIMEREMAINING_MS";
	}
	else
	{
		convArgs.args[convArgs.argCount++] = va("%d", seconds);
		reference = "MENU_TIMEREMAINING_S";
	}
	UI_ReplaceConversions(UI_SafeTranslateString(reference), &convArgs, output, sizeof(output));
	return va("%s", output);
}

// 0074E330  com_expressions_eval.cpp:2955 (140444C80)
void GetWeaponOptionUnlockPLevel(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	Operand source;
	GetOperand(dataStack, &source);
	AddIntToStack(dataStack, &operandResult, BG_GetWeaponOptionUnlockPLevel(GetSourceInt(&source)));
}

// 0074EF40  com_expressions_eval.cpp:3164 (1404459F0; LiveStats_IsItemAttachmentRecentlyUnlocked 008D7BC0 inlined)
void IsItemAttachmentRecentlyUnlocked(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList operandList;
	int result = 0;
	GetOperandList(dataStack, &operandList);
	if (operandList.operandCount == 2)
	{
		const int itemIndex = GetSourceInt(&operandList.operands[0]);
		const int attachmentNum = GetSourceInt(&operandList.operands[1]);
		const int attachment = GetAttachment(itemIndex, attachmentNum);
		const int controllerIndex = Com_LocalClient_GetControllerIndex(localClientNum);
		if ((unsigned int)itemIndex < 64)
			result = (store_recentlyUnlockedAttachments[controllerIndex][itemIndex] >> (attachment & 63)) & 1;
	}
	else
	{
		Expression_Error("Expected 2 parameters to IsItemAttachmentRecentlyUnlocked()\n");
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 0074FC00  com_expressions_eval.cpp:3419 (140446950)
void GetDefaultClassSlot(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	GetOperandList(dataStack, &list);
	int result = 0;
	if (list.operandCount == 2)
	{
		const char *className = GetSourceString(&list.operands[0]);
		const char *slotName = GetSourceString(&list.operands[1]);
		result = BG_UnlockablesGetDefaultClassSlotIndexFromName(className, slotName);
	}
	else
	{
		Expression_Error("Expected 2 parameters to GetDefaultClassSlot()\n");
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 0074FD10  com_expressions_eval.cpp:3446 (140446B30)
void GetItemAttachment(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	GetOperandList(dataStack, &list);
	int result = 0;
	if (list.operandCount == 2)
	{
		const int itemIndex = GetSourceInt(&list.operands[0]);
		const int attachmentNum = GetSourceInt(&list.operands[1]);
		result = GetAttachment(itemIndex, attachmentNum);
	}
	else
	{
		Expression_Error("Expected 2 parameters to GetItemAttachment()\n");
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 007503C0  com_expressions_eval.cpp:3596 (140447530)
void GetKeyBinding(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand source;
	GetOperand(dataStack, &source);
	const char *string;
	if (source.dataType == VAL_STRING)
	{
		UI_GetKeyBindingLocalizedString(localClientNum, source.internals.string, s_keyBindingString, 0);
		string = s_keyBindingString;
	}
	else
	{
		Expression_Error(" Must use a string as KeyBinding() parameter, not a %s\n", GetNameForValueType(source.dataType));
		string = "";
	}
	source.dataType = VAL_STRING;  // the result takes the argument's place, here and in the next function
	source.internals.string = string;
	AddOperandToStack(dataStack, &source);
}

// 00750470  com_expressions_eval.cpp:3619 (1404476A0): slots 1 to 4
void GetActionSlotUsable(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand source;
	GetOperand(dataStack, &source);
	const int slot = GetSourceInt(&source);
	int usable = 0;
	if ((unsigned int)(slot - 1) < 4)
		usable = CG_ActionSlotIsUsable(localClientNum, (unsigned int)(slot - 1));
	else
		Expression_Error("UI Expression Error: ActionSlot() slot ID should be in range (1,%i) not %i.\n", 4, slot);
	source.dataType = VAL_INT;
	source.internals.intVal = usable;
	AddOperandToStack(dataStack, &source);
}

// 00750750  com_expressions_eval.cpp:3721 (140447CD0)
void IsMenuOpen(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	Operand source;
	GetOperand(dataStack, &source);
	int result = 0;
	if (source.dataType == VAL_STRING)
		result = Menu_IsMenuOpenAndVisible(localClientNum, source.internals.string);
	else
		Expression_Error(" Must use a string as the name of a menu, not a %s\n", GetNameForValueType(source.dataType));
	AddIntToStack(dataStack, &operandResult, result);
}

// 007510B0  com_expressions_eval.cpp:3900 (140448110)
void ToUpper(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	Operand source;
	GetOperand(dataStack, &source);
	AddStringToStack(dataStack, &operandResult, UI_ToUpper(GetSourceString(&source)));
}

// 00751720  com_expressions_eval.cpp:4105 (1404489C0): pushes nothing for a bomb after the second; one before the first
// isn't refused
void GetBombTime(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	Operand source;
	GetOperand(dataStack, &source);
	const int bombIndex = GetSourceInt(&source);
	if (bombIndex >= 2)
	{
		Expression_Error(" The bomb index %d is not less than BOMB_TIMER_COUNT\n", bombIndex);
		return;
	}
	AddIntToStack(dataStack, &operandResult, cgArray->bombTimer[bombIndex]);
}

// 00751A40  com_expressions_eval.cpp:4297 (140449200)
void GetGameMessageWindowActive(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	Operand source;
	GetOperand(dataStack, &source);
	const int windowIndex = GetSourceInt(&source);
	int result = 0;
	if (Con_IsValidGameMessageWindow(windowIndex))
		result = Con_IsGameMessageWindowActive(localClientNum, windowIndex);
	else
		Expression_Error("UI Script error: gameMsgWndActive was passed an invalid window index\n");
	AddIntToStack(dataStack, &operandResult, result);
}

// 007523E0  com_expressions_eval.cpp:4650 (14044A210)
void EmblemIconUnlockDesc(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	Operand source;
	GetOperand(dataStack, &source);
	const ControllerIndex_t controllerIndex = Com_LocalClient_GetControllerIndex(localClientNum);
	const short id = (short)GetSourceInt(&source);
	AddStringToStack(dataStack, &operandResult, CopyTempString(BG_EmblemsGetIconUnlockDesc(controllerIndex, id)));
}

// 00752C10  com_expressions_eval.cpp:4929 (14044B3A0; BG_EmblemsGetBackgroundID inlined)
void EmblemBackgroundUnlockDesc(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	Operand source;
	GetOperand(dataStack, &source);
	const ControllerIndex_t controllerIndex = Com_LocalClient_GetControllerIndex(localClientNum);
	const int index = GetSourceInt(&source);
	const short id = index >= 0 && index < s_emblemSet->backgroundLookupCount ? s_emblemSet->backgroundLookup[index] : -1;
	AddStringToStack(dataStack, &operandResult, CopyTempString(BG_EmblemsGetBackgroundUnlockDesc(controllerIndex, id)));
}

// 00744180  com_expressions_eval.cpp:5188 (14044C6C0; UI_ReplaceConversionString 00716AF0 inlined)
void GetTotalPlayersOnlineString(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	char totalPlayersOnlineString[1024];
	char output[1024];
	FormatStringWithCommas(totalPlayersOnlineString, LiveGroups_GetCount("online"));
	const char *sourceString = UI_SafeTranslateString("XBOXLIVE_TOTALUSERCOUNT");
	ConversionArguments convArgs = {1, {totalPlayersOnlineString}};
	UI_ReplaceConversions(sourceString, &convArgs, output, sizeof(output));
	AddStringToStack(dataStack, &operandResult, va("%s", output));
}

// 00753900  com_expressions_eval.cpp:5416 (14044D1D0)
void GetDemoSegmentInformation(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	const char *result = "";
	OperandList list;
	GetOperandList(dataStack, &list);
	if (list.operandCount == 2)
	{
		const int index = GetSourceInt(&list.operands[0]);
		result = Demo_GetSegmentInformation(index, GetSourceString(&list.operands[1]));
	}
	else
	{
		Expression_Error("Expected 2 parameters to getDemoSegmentInformation()\n");
	}
	AddStringToStack(dataStack, &operandResult, result);
}

// 00753BD0  com_expressions_eval.cpp:5504 (14044DA30): names the lobby's host
void GetTheaterFilmNotSelectedMessage(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	char outputString[1024];
	ConversionArguments convArgs = {1, {g_lobbyData.partyMembers[g_lobbyData.currentHost.hostNum].gamertag}};
	UI_ReplaceConversions(UI_SafeTranslateString("MENU_THEATER_FILM_NOT_SELECTED"), &convArgs, outputString,
	                      sizeof(outputString));
	AddStringToStack(dataStack, &operandResult, CopyTempString(outputString));
}

// 007543F0  com_expressions_eval.cpp:5728 (14044E960; BG_UnlockablesIsItemEquipped 0095A080 inlined). Nothing
// checks that the item is there: the original then crashes, reading its loadout slot through a null pointer.
void IsItemEquipped(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	GetOperandList(dataStack, &list);
	int result = 0;
	if (list.operandCount == 2)
	{
		const ControllerIndex_t controllerIndex = Com_LocalClient_GetControllerIndex(localClientNum);
		const int itemIndex = list.operands[0].internals.intVal;
		const unsigned int slot = (unsigned int)GetItemInfo(itemIndex)->loadoutSlot;
		if (slot != 0xFFFFFFFF && slot < LOADOUTSLOT_COUNT && s_loadoutNames[slot])
		{
			result = itemIndex == BG_UnlockablesGetLocalEquippedItemInSlot(
									  controllerIndex, (loadoutClass_t)list.operands[1].internals.intVal,
									  s_loadoutNames[slot]);
		}
	}
	else
	{
		Expression_Error("UI Expression Error: Expected 2 parameters to IsItemEquipped()\n");
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 00754890  com_expressions_eval.cpp:5814 (14044EE70): the attach point isn't checked against the item's six counts
void GetNumItemAttachmentsWithAttachPoint(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	int result = 0;
	OperandList list;
	GetOperandList(dataStack, &list);
	if (list.operandCount == 2)
	{
		const int itemIndex = GetSourceInt(&list.operands[0]);
		const int attachPoint = GetSourceInt(&list.operands[1]);
		if (const itemInfo_t *info = GetItemInfo(itemIndex))
			result = info->numAttachments[attachPoint];
	}
	else
	{
		Expression_Error("Expected 2 parameters to GetNumItemAttachmentsWithAttachPoint()\n");
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 00745C00  com_expressions_eval.cpp:7099 (1404513E0). The clan tag's feature (its colour) is still looked up, but the
// Store's PartyUI_NameWithClan doesn't use it.
void GetClanTagAndName(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	const ControllerIndex_t controllerIndex = Com_LocalClient_GetControllerIndex(localClientNum);
	const char *name = store_143052692 + (long long)controllerIndex * 0x1170;
	const int feature = LiveStats_GetClanTagFeature(controllerIndex);
	const char *clanName = Clan_GetName(controllerIndex);
	AddStringToStack(dataStack, &operandResult, CopyTempString(PartyUI_NameWithClan(feature, clanName, name)));
}

// 00757700  com_expressions_eval.cpp:8920 (140454180): always -1
void lbGetCache(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	GetOperandList(dataStack, &list);
	if (list.operandCount != 1)
		Expression_Error("Expected 1 parameters to lbGetCache( colIndex )\n");
	AddIntToStack(dataStack, &operandResult, -1);
}

// 007583F0  com_expressions_eval.cpp:9384 (140455C90)
void TableLookupGetColumnValueForRow(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	GetOperandList(dataStack, &list);
	const char *result = "";
	if (list.operandCount == 3)
	{
		const StringTable *tablePtr;
		StringTable_GetAsset(GetSourceString(&list.operands[0]), &tablePtr);
		const int column = GetSourceInt(&list.operands[2]);
		const int row = GetSourceInt(&list.operands[1]);
		result = StringTable_GetColumnValueForRow(tablePtr, row, column);
	}
	else
	{
		Expression_Error("UI Expression Error: Expected 3 params to function TableLookup_GetColumnValueForRow ( <table>, "
		                 "<row>, <column>), found %i\n", list.operandCount);
	}
	AddStringToStack(dataStack, &operandResult, result);
}

// 00758990  com_expressions_eval.cpp:9673 (140456D30)
void GetClassBonus(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	GetOperandList(dataStack, &list);
	int result = 0;
	if (list.operandCount == 1)
	{
		const StringTable *tablePtr;
		StringTable_GetAsset("mp/classbonustable.csv", &tablePtr);
		const char *className = GetSourceString(&list.operands[0]);
		result = GetClassBonusInternal(localClientNum, tablePtr, className);
	}
	else
	{
		Expression_Error("UI Expression Error: Expected 1 params to function GetClassBonus, found %i\n", list.operandCount);
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 00758AD0  com_expressions_eval.cpp:9709 (140456E90)
void GetCACItemIndex(LocalClientNum_t localClientNum, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	int result = 0;
	GetOperandList(dataStack, &list);
	if (list.operandCount == 2)
	{
		const int itemIndex = BG_UnlockablesGetLocalEquippedItemInSlot(
			Com_LocalClient_GetControllerIndex(localClientNum), (loadoutClass_t)list.operands[0].internals.intVal,
			list.operands[1].internals.string);
		if (itemIndex != -1)
			result = itemIndex;
	}
	else
	{
		Expression_Error("Expected 2 parameters to getCACItemIndex()\n");
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 00746E50  com_expressions_eval.cpp:9744 (140456F70)
void GetMachineID(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	AddStringToStack(dataStack, &operandResult, "????????????????????");
}

// 00758D60  com_expressions_eval.cpp:9861 (140457280): the lobby, or without one the party, must fit
void CanSwitchToLobby(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	int result = 1;
	OperandList list;
	GetOperandList(dataStack, &list);
	if (list.operandCount == 2)
	{
		const int maxPlayers = GetSourceInt(&list.operands[0]);
		const int maxLocalPlayers = GetSourceInt(&list.operands[1]);
		PartyData_s *party = nullptr;
		if (g_lobbyData.party_systemActive == 1 && g_lobbyData.inParty)  // Party_InParty, inlined
			party = &g_lobbyData;
		else if (g_partyData.party_systemActive == 1 && g_partyData.inParty)
			party = &g_partyData;
		if (party)
		{
			if (maxLocalPlayers < PartyClient_GetLargestSplitscreenMemberCount(party))
				result = 0;
			if (maxPlayers < PartyClient_CountMembers(party))
				result = 0;
		}
	}
	else
	{
		Expression_Error("UI Expression Error: Expected 2 parameters to CanSwitchToLobby( <max players>, <max local "
		                 "players>)\n");
		result = 0;
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 007594E0  com_expressions_eval.cpp:10084 (140457DE0; com_math.cpp's irand inlined): from the first up to but not
// including the second
void RandomIntRange(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	GetOperandList(dataStack, &list);
	int result = 0;
	if (list.operandCount == 2)
	{
		const int max = GetSourceInt(&list.operands[1]);
		const int min = GetSourceInt(&list.operands[0]);
		holdrand = holdrand * 0x343FD + 0x269EC3;
		result = (int)(((long long)(holdrand >> 17) * (max - min)) >> 15) + min;
	}
	else
	{
		Expression_Error("UI Expression Error: Expected at 2 parameters to RandomIntRange()\n");
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 007595F0  com_expressions_eval.cpp:10152 (140457F10)
void MinValue(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	GetOperandList(dataStack, &list);
	float result = 0.0f;
	if (list.operandCount < 1)
	{
		Expression_Error("UI Expression Error: Expected at least 1 parameter to min()\n");
	}
	else
	{
		result = GetSourceFloat(&list.operands[0]);
		for (int i = 1; i < list.operandCount; ++i)
		{
			const float value = GetSourceFloat(&list.operands[i]);
			result = value < result ? value : result;
		}
	}
	AddFloatToStack(dataStack, &operandResult, result);
}

// 00759760  com_expressions_eval.cpp:10184 (140458070)
void MaxValue(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list;
	GetOperandList(dataStack, &list);
	float result = 0.0f;
	if (list.operandCount < 1)
	{
		Expression_Error("UI Expression Error: Expected at least 1 parameter to max()\n");
	}
	else
	{
		result = GetSourceFloat(&list.operands[0]);
		for (int i = 1; i < list.operandCount; ++i)
		{
			const float value = GetSourceFloat(&list.operands[i]);
			result = value > result ? value : result;
		}
	}
	AddFloatToStack(dataStack, &operandResult, result);
}

// 0075A380  com_expressions_eval.cpp:10520 (140459180): pushes nothing for a string
void RPN_OP_NEGATE(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand source;
	GetOperand(dataStack, &source);
	if (source.dataType == VAL_INT)
	{
		source.internals.intVal = -source.internals.intVal;
	}
	else if (source.dataType == VAL_FLOAT)
	{
		source.internals.floatVal = -source.internals.floatVal;
	}
	else
	{
		Expression_Error(" trying to negate a string: %s\n", source.internals.string);
		return;
	}
	AddOperandToStack(dataStack, &source);
}

// 0075BBB0  com_expressions_eval.cpp:10996 (14045AAC0): two lists of parameters become one. With one missing, nothing is
// pushed.
void RPN_OP_COMMA(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	OperandList list1;
	OperandList list2;
	if (!GetOperandList(dataStack, &list2) || !GetOperandList(dataStack, &list1))
		return;
	const int count = list1.operandCount + list2.operandCount;
	if (count > 10)
	{
		Expression_Error("UI Script error: No function takes %i parameters\n", count);
		AddIntToStack(dataStack, &operandResult, 0);
		return;
	}
	dataStack->stack[dataStack->numOperandLists].operandCount = count;
	Operand *operand = dataStack->stack[dataStack->numOperandLists].operands;
	for (int i = 0; i < list1.operandCount; ++i)
		*operand++ = list1.operands[i];
	for (int i = 0; i < list2.operandCount; ++i)
		*operand++ = list2.operands[i];
	++dataStack->numOperandLists;
}

// 0075BD40  com_expressions_eval.cpp:11045 (14045AC40)
void ApproxEquals(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	int result = 0;
	OperandList list;
	GetOperandList(dataStack, &list);
	if (list.operandCount == 3)
	{
		const float valueA = GetSourceFloat(&list.operands[0]);
		const float valueB = GetSourceFloat(&list.operands[1]);
		const float tolerance = GetSourceFloat(&list.operands[2]);
		if (!(fabsf(valueA - valueB) >= tolerance))  // < tolerance, compiled so that a NaN is one that is equal
			result = 1;
	}
	else
	{
		Expression_Error("UI Expression Error: Expected at least 3 parameters to approxEquals( valueA, valueB, tolerance "
		                 ")\n");
	}
	AddIntToStack(dataStack, &operandResult, result);
}

// 0075BE30  com_expressions_eval.cpp:11157 (14045AE20): 64-bit numbers travel as strings, here and below
void Add64(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	const char *result = "";
	OperandList list;
	GetOperandList(dataStack, &list);
	if (list.operandCount == 2)
	{
		const unsigned long long a = (unsigned long long)_atoi64(list.operands[0].internals.string);
		const unsigned long long b = (unsigned long long)_atoi64(list.operands[1].internals.string);
		result = va("%llu", a + b);
	}
	else
	{
		Expression_Error("Binary operator function Add64() needs 2 operand parameters. Got %d\n", list.operandCount);
	}
	AddStringToStack(dataStack, &operandResult, result);
}

// 0075BF10  com_expressions_eval.cpp:11181 (14045AF00)
void Sub64(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	const char *result = "";
	OperandList list;
	GetOperandList(dataStack, &list);
	if (list.operandCount == 2)
	{
		const unsigned long long a = (unsigned long long)_atoi64(list.operands[0].internals.string);
		const unsigned long long b = (unsigned long long)_atoi64(list.operands[1].internals.string);
		result = va("%llu", a - b);
	}
	else
	{
		Expression_Error("Binary operator function Sub64() needs 2 operand parameters. Got %d\n", list.operandCount);
	}
	AddStringToStack(dataStack, &operandResult, result);
}

// 0075BFF0  com_expressions_eval.cpp:11205 (14045AFE0): "" for a division by 0
void Div64(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	const char *result = "";
	OperandList list;
	GetOperandList(dataStack, &list);
	if (list.operandCount == 2)
	{
		const unsigned long long a = (unsigned long long)_atoi64(list.operands[0].internals.string);
		const unsigned long long b = (unsigned long long)_atoi64(list.operands[1].internals.string);
		if (b)
			result = va("%llu", a / b);
	}
	else
	{
		Expression_Error("Binary operator function Div64() needs 2 operand parameters. Got %d\n", list.operandCount);
	}
	AddStringToStack(dataStack, &operandResult, result);
}

// 0075C0E0  com_expressions_eval.cpp:11232 (14045B0D0)
void Mul64(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	const char *result = "";
	OperandList list;
	GetOperandList(dataStack, &list);
	if (list.operandCount == 2)
	{
		const unsigned long long a = (unsigned long long)_atoi64(list.operands[0].internals.string);
		const unsigned long long b = (unsigned long long)_atoi64(list.operands[1].internals.string);
		result = va("%llu", a * b);
	}
	else
	{
		Expression_Error("Binary operator function Mul64() needs 2 operand parameters. Got %d\n", list.operandCount);
	}
	AddStringToStack(dataStack, &operandResult, result);
}

// 0075C290  com_expressions_eval.cpp:11413 (14045B7A0): a mode that isn't valid is reported and tested all the same
void GameMode_IsMode(LocalClientNum_t, itemDef_s *, OperandStack *dataStack)
{
	Operand operandResult;
	Operand source;
	GetOperand(dataStack, &source);
	const int mode = source.internals.intVal;
	if (source.dataType != VAL_INT || mode < 1 || mode > 8)
		Expression_Error("GameMode_IsMode needs a valid gamemode passed in.\n");
	AddIntToStack(dataStack, &operandResult, (store_143ED8224 >> (mode & 31)) & 1);  // Com_GameMode_IsMode, inlined
}

// 0075C360  com_expressions_eval.cpp:11594 (14045B990). The Store's takes one result, so its count argument is gone.
// Nothing checks that the constants fit the 60 lists of the stack.
bool EvaluateExpression(LocalClientNum_t localClientNum, itemDef_s *item, ExpressionStatement *statement, Operand *result)
{
	OperandStack dataStack;
	expressionRpn *rpn = (expressionRpn *)statement->rpn;
	s_currentStatement = statement;
	dataStack.numOperandLists = 0;
	dataStack.stack[0].operandCount = 0;
	dataStack.stack[0].operands[1].dataType = VAL_INT;
	for (; rpn->type != RPN_END; ++rpn)
	{
		switch (rpn->type)
		{
		case RPN_CONSTANT:
		{
			OperandList *list = &dataStack.stack[dataStack.numOperandLists];
			list->operands[0] = rpn->data.constant;
			list->operandCount = 1;
			list->operands[1].dataType = VAL_ADDRESS;  // where the constant came from
			list->operands[1].internals.string = (const char *)&rpn->data.constant;
			++dataStack.numOperandLists;
			break;
		}
		case RPN_CMD_IDX:
		{
			int index = rpn->data.cmdIdx;
			rpn->type = RPN_CMD;
			if (index > 23)  // past the operators: a function, by the order the parser met them in
				index = s_indexToFunctionMap[index - 24] + 24;
			rpn->data.cmd = rpnFunctions[index];
			rpn->data.cmd(localClientNum, item, &dataStack);
			break;
		}
		case RPN_CMD:
			rpn->data.cmd(localClientNum, item, &dataStack);
			break;
		}
	}
	if (dataStack.numOperandLists > 1)
	{
		Expression_Error("stray operands in expression\n");
	}
	else if (dataStack.numOperandLists == 0)
	{
		Expression_Error("At the end of EvaluateExpression, we have no operands!");
	}
	else if (dataStack.stack[0].operandCount != 1)
	{
		Expression_Error("Incorrect number of results in expression\n");
	}
	else
	{
		*result = dataStack.stack[0].operands[0];
		s_currentStatement = nullptr;
		return true;
	}
	s_currentStatement = nullptr;
	return false;
}

// 0075C510  com_expressions_eval.cpp:11675 (14045BB40)
const char *GetExpressionResultString(LocalClientNum_t localClientNum, itemDef_s *item, ExpressionStatement *statement)
{
	Operand result;
	if (!EvaluateExpression(localClientNum, item, statement, &result))
		return "";
	int length;
	if (result.dataType == VAL_INT)
		length = Com_sprintf(s_expressionResultString, sizeof(s_expressionResultString), "%i", result.internals.intVal);
	else if (result.dataType == VAL_FLOAT)
		length = Com_sprintf(s_expressionResultString, sizeof(s_expressionResultString), "%f", (double)result.internals.floatVal);
	else if (result.dataType == VAL_STRING)
		length = Com_sprintf(s_expressionResultString, sizeof(s_expressionResultString), "%s", result.internals.string);
	else
		return "";
	if (length < 0)
		Expression_Warn("Expression result string has been truncated, longer than %d characters: %s...\n", 2048, s_expressionResultString);
	return s_expressionResultString;
}
#endif
