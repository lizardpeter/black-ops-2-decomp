// database/db_load.cpp, Store build: what a menu points to: its items, their scripts and their expressions. The server has
// these in ui/ui_shared_load_db.h and universal/com_expressions_load_db.h, compiled into the same file.
// db_load_assets_store.cpp says how the loaders work. Each comment gives the server's address and the Store MP's.
#define T6_SOURCE "database/db_load.cpp"
#ifdef T6_STORE
#include "database/db_load_assets_store.h"
#include "universal/com_expressions_eval_store.h"

extern expressionRpn *varexpressionRpn;
extern expressionRpnDataUnion *varexpressionRpnDataUnion;
extern Operand *varOperand;
extern operandInternalDataUnion *varoperandInternalDataUnion;
extern ExpressionStatement *varExpressionStatement;
extern ScriptCondition *varScriptCondition;
extern ScriptCondition *varScriptConditionNext;
extern GenericEventScript *varGenericEventScript;
extern GenericEventScript *varGenericEventScriptNext;
extern GenericEventHandler *varGenericEventHandler;
extern GenericEventHandler *varGenericEventHandlerNext;
extern ItemKeyHandler *varItemKeyHandler;
extern ItemKeyHandler *varItemKeyHandlerNext;
extern editFieldDef_s **vareditFieldDef_ptr;
extern editFieldDef_s *vareditFieldDef_t;
extern multiDef_s **varmultiDef_ptr;
extern multiDef_s *varmultiDef_t;
extern profileMultiDef_s **varprofileMultiDef_ptr;
extern profileMultiDef_s *varprofileMultiDef_t;
extern enumDvarDef_s **varenumDvarDef_ptr;
extern enumDvarDef_s *varenumDvarDef_t;
extern MenuRow *varMenuRow;
extern MenuCell *varMenuCell;
extern windowDef_t *varWindow;
extern windowDef_t *varwindowDef_t;
extern animParamsDef_t **varanimParamsDef_ptr;
extern animParamsDef_t *varanimParamsDef_t;
extern imageDef_s **varimageDef_ptr;
extern imageDef_s *varimageDef_t;
extern ownerDrawDef_s **varownerDrawDef_ptr;
extern ownerDrawDef_s *varownerDrawDef_t;
extern listBoxDef_s **varlistBoxDef_ptr;
extern listBoxDef_s *varlistBoxDef_t;
extern focusDefData_t *varfocusDefData_t;
extern focusItemDef_s **varfocusItemDef_ptr;
extern focusItemDef_s *varfocusItemDef_t;
extern gameMsgDef_s **vargameMsgDef_ptr;
extern gameMsgDef_s *vargameMsgDef_t;
extern textDefData_t *vartextDefData_t;
extern textExp_s *vartextExp_t;
extern textDef_s **vartextDef_ptr;
extern textDef_s *vartextDef_t;
extern rectData_s *varrectData_t;
extern itemDefData_t *varitemDefData_t;
extern UIAnimInfo *varUIAnimInfo;
extern itemDef_s **varitemDef_ptr;
extern itemDef_s *varitemDef_t;
extern menuDef_t *varmenuDef_t;

void Load_GenericEventHandler(bool atStreamStart);

// one element of 0053D500 Load_expressionRpnArray  universal/com_expressions_load_db.h:1025 (1402016F0): only a
// constant's string is elsewhere
void Load_expressionRpn(bool)
{
	if (!Load_Stream(false, varexpressionRpn, sizeof(*varexpressionRpn)))
		return;
	varexpressionRpnDataUnion = &varexpressionRpn->data;
	if (varexpressionRpn->type != RPN_CONSTANT)
		return;
	varOperand = &varexpressionRpnDataUnion->constant;
	if (!Load_Stream(false, varOperand, sizeof(*varOperand)))
		return;
	varoperandInternalDataUnion = &varOperand->internals;
	if (varOperand->dataType == VAL_STRING)
	{
		varXString = &varoperandInternalDataUnion->string;
		Load_XString(false);
	}
}

// 0053D5B0  universal/com_expressions_load_db.h:1400 (140201770)
void Load_ExpressionStatement(bool)
{
	if (!Load_Stream(false, varExpressionStatement, sizeof(*varExpressionStatement)))
		return;
	Load_Name(const_cast<const char **>(&varExpressionStatement->filename));
	if (!varExpressionStatement->rpn)
		return;
	if (reinterpret_cast<unsigned long long>(varExpressionStatement->rpn) == DB_INLINE)
	{
		Load_Here(varExpressionStatement->rpn, *reinterpret_cast<void **>(&varexpressionRpn), 3);
		Load_Array(true, varexpressionRpn, varExpressionStatement->numRpn, Load_expressionRpn);
	}
	else
		DB_ConvertOffsetToPointer(&varExpressionStatement->rpn);
}
static inline void Load_Expression(ExpressionStatement *statement)  // name made up
{
	varExpressionStatement = statement;
	Load_ExpressionStatement(false);
}

// 005445F0  ui/ui_shared_load_db.h:4974 (140201860): a list, one after the other
void Load_ScriptCondition(bool atStreamStart)
{
	while (Load_Stream(atStreamStart, varScriptCondition, sizeof(*varScriptCondition)))
	{
		if (!varScriptCondition->next)
			return;
		Load_Here(varScriptCondition->next, varScriptConditionNext, 3);
		if (!Load_Stream(true, varScriptConditionNext, sizeof(*varScriptConditionNext)))
			return;
		varScriptCondition = varScriptConditionNext;
		atStreamStart = false;
	}
}

// 00544670  ui/ui_shared_load_db.h:5115 (1402018F0)
void Load_GenericEventScript(bool atStreamStart)
{
	while (Load_Stream(atStreamStart, varGenericEventScript, sizeof(*varGenericEventScript)))
	{
		if (varGenericEventScript->prerequisites)
		{
			Load_Here(varGenericEventScript->prerequisites, varScriptCondition, 3);
			Load_ScriptCondition(true);
		}
		Load_Expression(&varGenericEventScript->condition);
		Load_Name(&varGenericEventScript->action);
		if (!varGenericEventScript->next)
			return;
		Load_Here(varGenericEventScript->next, varGenericEventScriptNext, 3);
		if (!Load_Stream(true, varGenericEventScriptNext, sizeof(*varGenericEventScriptNext)))
			return;
		varGenericEventScript = varGenericEventScriptNext;
		atStreamStart = false;
	}
}

// 00544750  ui/ui_shared_load_db.h:5278 (1402019E0)
void Load_GenericEventHandler(bool atStreamStart)
{
	while (Load_Stream(atStreamStart, varGenericEventHandler, sizeof(*varGenericEventHandler)))
	{
		Load_Name(&varGenericEventHandler->name);
		if (varGenericEventHandler->eventScript)
		{
			Load_Here(varGenericEventHandler->eventScript, varGenericEventScript, 3);
			Load_GenericEventScript(true);
		}
		if (!varGenericEventHandler->next)
			return;
		Load_Here(varGenericEventHandler->next, varGenericEventHandlerNext, 3);
		if (!Load_Stream(true, varGenericEventHandlerNext, sizeof(*varGenericEventHandlerNext)))
			return;
		varGenericEventHandler = varGenericEventHandlerNext;
		atStreamStart = false;
	}
}

// 00544820  ui/ui_shared_load_db.h:5416 (140201AB0)
void Load_ItemKeyHandler(bool atStreamStart)
{
	while (Load_Stream(atStreamStart, varItemKeyHandler, sizeof(*varItemKeyHandler)))
	{
		if (varItemKeyHandler->keyScript)
		{
			Load_Here(varItemKeyHandler->keyScript, varGenericEventScript, 3);
			Load_GenericEventScript(true);
		}
		if (!varItemKeyHandler->next)
			return;
		Load_Here(varItemKeyHandler->next, varItemKeyHandlerNext, 3);
		if (!Load_Stream(true, varItemKeyHandlerNext, sizeof(*varItemKeyHandlerNext)))
			return;
		varItemKeyHandler = varItemKeyHandlerNext;
		atStreamStart = false;
	}
}

// 0053D630  ui/ui_shared_load_db.h:5656 (140201B70)
void Load_editFieldDef_ptr(bool)
{
	if (Load_Pointer(vareditFieldDef_ptr, vareditFieldDef_t))
		Load_Stream(true, vareditFieldDef_t, sizeof(*vareditFieldDef_t));
}

// name made up: 32 strings
static inline void Load_XString32(const char **strings)
{
	varXString = strings;
	Load_Array(false, varXString, 32, Load_XString);
}
// 0053D690  ui/ui_shared_load_db.h:5720 (140201BD0)
void Load_multiDef_t(bool)
{
	if (!Load_Stream(true, varmultiDef_t, sizeof(*varmultiDef_t)))
		return;
	Load_XString32(varmultiDef_t->dvarList);
	Load_XString32(varmultiDef_t->dvarStr);
}
// 0053D6E0  ui/ui_shared_load_db.h:5807 (140201CB0)
void Load_multiDef_ptr(bool)
{
	if (Load_Pointer(varmultiDef_ptr, varmultiDef_t))
		Load_multiDef_t(true);
}
// 0053D730  ui/ui_shared_load_db.h:5871 (140201D10)
void Load_profileMultiDef_t(bool)
{
	if (!Load_Stream(true, varprofileMultiDef_t, sizeof(*varprofileMultiDef_t)))
		return;
	Load_XString32(varprofileMultiDef_t->profileVarList);
	Load_XString32(varprofileMultiDef_t->profileVarStr);
}
// 0053D780  ui/ui_shared_load_db.h:5958 (140201DF0)
void Load_profileMultiDef_ptr(bool)
{
	if (Load_Pointer(varprofileMultiDef_ptr, varprofileMultiDef_t))
		Load_profileMultiDef_t(true);
}

// 0053D7D0  ui/ui_shared_load_db.h:6084 (140201E50)
void Load_enumDvarDef_ptr(bool)
{
	if (Load_Pointer(varenumDvarDef_ptr, varenumDvarDef_t) &&
	    Load_Stream(true, varenumDvarDef_t, sizeof(*varenumDvarDef_t)))
		Load_Name(&varenumDvarDef_t->enumDvarName);
}

// one element of 0053D840 Load_MenuCellArray  ui/ui_shared_load_db.h:6268, inlined: a cell's own text of maxChars
static inline void Load_MenuCell(bool)
{
	if (!Load_Stream(false, varMenuCell, sizeof(*varMenuCell)) || !varMenuCell->stringValue)
		return;
	Load_Here(varMenuCell->stringValue, varchar, 0);
	Load_Stream(true, varchar, varMenuCell->maxChars);
}
// one element of 0053D8D0 Load_MenuRowArray  ui/ui_shared_load_db.h:6361 (140201ED0): as many cells as the list has columns
void Load_MenuRow(bool)
{
	if (!Load_Stream(false, varMenuRow, sizeof(*varMenuRow)))
		return;
	if (varMenuRow->cells)
	{
		Load_Here(varMenuRow->cells, varMenuCell, 3);
		Load_Array(true, varMenuCell, varlistBoxDef_t->numColumns, Load_MenuCell);
	}
	if (varMenuRow->eventName)
	{
		Load_Here(varMenuRow->eventName, varchar, 0);
		Load_Stream(true, varchar, 32);
	}
	if (varMenuRow->onFocusEventName)
	{
		Load_Here(varMenuRow->onFocusEventName, varchar, 0);
		Load_Stream(true, varchar, 32);
	}
}

// 00544940  ui/ui_shared_load_db.h:6645 (140202020)
void Load_windowDef_t(bool)
{
	if (!Load_Stream(false, varwindowDef_t, sizeof(*varwindowDef_t)))
		return;
	Load_Name(&varwindowDef_t->name);
	Load_Name(&varwindowDef_t->group);
	varMaterialHandle = &varwindowDef_t->background;
	Load_MaterialHandle(false);
}
static inline void Load_Window(windowDef_t *window)  // name made up: the window a menu or an item starts with
{
	varWindow = window;
	if (Load_Stream(false, varWindow, sizeof(*varWindow)))
	{
		varwindowDef_t = varWindow;
		Load_windowDef_t(false);
	}
}

// one element of 005449B0 Load_animParamsDef_ptrArray  ui/ui_shared_load_db.h:6961 (140202090), Load_animParamsDef_t 005448D0 inlined
void Load_animParamsDef_ptr(bool)
{
	if (!Load_Pointer(varanimParamsDef_ptr, varanimParamsDef_t) ||
	    !Load_Stream(true, varanimParamsDef_t, sizeof(*varanimParamsDef_t)))
		return;
	Load_Name(&varanimParamsDef_t->name);
	if (varanimParamsDef_t->onEvent)
	{
		Load_Here(varanimParamsDef_t->onEvent, varGenericEventHandler, 3);
		Load_GenericEventHandler(true);
	}
}

// 0053D9E0  ui/ui_shared_load_db.h:7064 (140202140)
void Load_imageDef_ptr(bool)
{
	if (Load_Pointer(varimageDef_ptr, varimageDef_t) && Load_Stream(true, varimageDef_t, sizeof(*varimageDef_t)))
		Load_Expression(&varimageDef_t->materialExp);
}
// 0053DA50  ui/ui_shared_load_db.h:7190 (1402021C0)
void Load_ownerDrawDef_ptr(bool)
{
	if (Load_Pointer(varownerDrawDef_ptr, varownerDrawDef_t) &&
	    Load_Stream(true, varownerDrawDef_t, sizeof(*varownerDrawDef_t)))
		Load_Expression(&varownerDrawDef_t->dataExp);
}

// 00544A40  ui/ui_shared_load_db.h:7254 (140202240)
void Load_listBoxDef_t(bool)
{
	if (!Load_Stream(true, varlistBoxDef_t, sizeof(*varlistBoxDef_t)))
		return;
	varMaterialHandle = &varlistBoxDef_t->selectIcon;
	Load_MaterialHandle(false);
	varMaterialHandle = &varlistBoxDef_t->backgroundItemListbox;
	Load_MaterialHandle(false);
	varMaterialHandle = &varlistBoxDef_t->highlightTexture;
	Load_MaterialHandle(false);
	if (varlistBoxDef_t->rows)
	{
		Load_Here(varlistBoxDef_t->rows, varMenuRow, 3);
		Load_Array(true, varMenuRow, varlistBoxDef_t->maxRows, Load_MenuRow);
	}
}
// 00544B00  ui/ui_shared_load_db.h:7433 (140202340)
void Load_listBoxDef_ptr(bool)
{
	if (Load_Pointer(varlistBoxDef_ptr, varlistBoxDef_t))
		Load_listBoxDef_t(true);
}

// 00544B50  ui/ui_shared_load_db.h:7497 (1402023A0): what the item's type says the focus data is
void Load_focusDefData_t(bool)
{
	switch (varitemDef_t->type)
	{
	case ITEM_TYPE_LISTBOX:
		varlistBoxDef_ptr = &varfocusDefData_t->listBox;
		Load_listBoxDef_ptr(false);
		break;
	case ITEM_TYPE_MULTI:
		varmultiDef_ptr = &varfocusDefData_t->multi;
		Load_multiDef_ptr(false);
		break;
	case ITEM_TYPE_PROFILE_MULTI:
		varprofileMultiDef_ptr = &varfocusDefData_t->profileMulti;
		Load_profileMultiDef_ptr(false);
		break;
	case 5:
	case 7:
	case 8:
	case 9:
	case 0xC:
	case 0xD:
	case 0xE:
	case 0x10:
	case 0x1E:
		vareditFieldDef_ptr = &varfocusDefData_t->editField;
		Load_editFieldDef_ptr(false);
		break;
	case ITEM_TYPE_DVARENUM:
		varenumDvarDef_ptr = &varfocusDefData_t->enumDvar;
		Load_enumDvarDef_ptr(false);
		break;
	}
}

// 00544C00  ui/ui_shared_load_db.h:7611 (140202430)
void Load_focusItemDef_t(bool)
{
	if (!Load_Stream(true, varfocusItemDef_t, sizeof(*varfocusItemDef_t)))
		return;
	Load_Name(&varfocusItemDef_t->mouseEnterText);
	Load_Name(&varfocusItemDef_t->mouseExitText);
	Load_Name(&varfocusItemDef_t->mouseEnter);
	Load_Name(&varfocusItemDef_t->mouseExit);
	if (varfocusItemDef_t->onKey)
	{
		Load_Here(varfocusItemDef_t->onKey, varItemKeyHandler, 3);
		Load_ItemKeyHandler(true);
	}
	varfocusDefData_t = &varfocusItemDef_t->focusTypeData;
	Load_focusDefData_t(false);
}
// 00544CD0  ui/ui_shared_load_db.h:7702 (140202500)
void Load_focusItemDef_ptr(bool)
{
	if (Load_Pointer(varfocusItemDef_ptr, varfocusItemDef_t))
		Load_focusItemDef_t(true);
}

// 0053DAC0  ui/ui_shared_load_db.h:7833 (140202560)
void Load_gameMsgDef_ptr(bool)
{
	if (Load_Pointer(vargameMsgDef_ptr, vargameMsgDef_t))
		Load_Stream(true, vargameMsgDef_t, sizeof(*vargameMsgDef_t));
}

// 00544DF0  ui/ui_shared_load_db.h:8165 (1402025C0), Load_textDefData_t 00544D20 inlined
void Load_textDef_t(bool)
{
	if (!Load_Stream(true, vartextDef_t, sizeof(*vartextDef_t)))
		return;
	Load_Name(&vartextDef_t->text);
	if (vartextDef_t->textExpData)
	{
		Load_Here(vartextDef_t->textExpData, vartextExp_t, 3);
		if (Load_Stream(true, vartextExp_t, sizeof(*vartextExp_t)))
			Load_Expression(&vartextExp_t->textExp);
	}
	vartextDefData_t = &vartextDef_t->textTypeData;
	switch (varitemDef_t->type)
	{
	case 3:
	case ITEM_TYPE_LISTBOX:
	case 5:
	case 7:
	case 8:
	case 9:
	case ITEM_TYPE_MULTI:
	case ITEM_TYPE_DVARENUM:
	case 0xC:
	case 0xD:
	case 0xE:
	case 0x10:
	case 0x14:
	case ITEM_TYPE_BLANK_BUTTON:
	case ITEM_TYPE_PROFILE_MULTI:
	case 0x1E:
		varfocusItemDef_ptr = &vartextDefData_t->focusItemDef;
		Load_focusItemDef_ptr(false);
		break;
	case ITEM_TYPE_GAME_MESSAGE_WINDOW:
		vargameMsgDef_ptr = &vartextDefData_t->gameMsgDef;
		Load_gameMsgDef_ptr(false);
		break;
	}
}

// 0053DB20  ui/ui_shared_load_db.h:8388 (1402026B0)
void Load_rectData_t(bool)
{
	if (!Load_Stream(true, varrectData_t, sizeof(*varrectData_t)))
		return;
	Load_Expression(&varrectData_t->rectXExp);
	Load_Expression(&varrectData_t->rectYExp);
	Load_Expression(&varrectData_t->rectWExp);
	Load_Expression(&varrectData_t->rectHExp);
}

// 00544EA0  ui/ui_shared_load_db.h:8529 (140202730): what the item's type says its data is
void Load_itemDefData_t(bool)
{
	switch (varitemDef_t->type)
	{
	case 1:
	case 3:
	case ITEM_TYPE_LISTBOX:
	case 5:
	case 7:
	case 8:
	case 9:
	case ITEM_TYPE_MULTI:
	case ITEM_TYPE_DVARENUM:
	case 0xC:
	case 0xD:
	case 0xE:
	case ITEM_TYPE_GAME_MESSAGE_WINDOW:
	case 0x10:
	case 0x12:
	case 0x14:
	case ITEM_TYPE_PROFILE_MULTI:
		vartextDef_ptr = &varitemDefData_t->textDef;
		if (Load_Pointer(vartextDef_ptr, vartextDef_t))
			Load_textDef_t(true);
		break;
	case ITEM_TYPE_IMAGE:
		varimageDef_ptr = &varitemDefData_t->imageDef;
		Load_imageDef_ptr(false);
		break;
	case 0x13:
	case ITEM_TYPE_BLANK_BUTTON:
		varfocusItemDef_ptr = &varitemDefData_t->blankButtonDef;
		Load_focusItemDef_ptr(false);
		break;
	case ITEM_TYPE_OWNERDRAW:
		varownerDrawDef_ptr = &varitemDefData_t->ownerDrawDef;
		Load_ownerDrawDef_ptr(false);
		break;
	}
}

// 00544FB0  ui/ui_shared_load_db.h:8631 (140202810)
void Load_UIAnimInfo(bool)
{
	if (!Load_Stream(true, varUIAnimInfo, sizeof(*varUIAnimInfo)) || !varUIAnimInfo->animStates)
		return;
	Load_Here(varUIAnimInfo->animStates, varanimParamsDef_ptr, 3);
	Load_Array(true, varanimParamsDef_ptr, varUIAnimInfo->animStateCount, Load_animParamsDef_ptr);
}

// 00545010  ui/ui_shared_load_db.h:8700 (1402028C0)
void Load_itemDef_t(bool)
{
	if (!Load_Stream(true, varitemDef_t, sizeof(*varitemDef_t)))
		return;
	Load_Window(&varitemDef_t->window);
	Load_Name(&varitemDef_t->dvar);
	Load_Name(&varitemDef_t->profileVar);
	Load_Name(&varitemDef_t->dvarTest);
	Load_Name(&varitemDef_t->enableDvar);
	varitemDefData_t = &varitemDef_t->typeData;
	Load_itemDefData_t(false);
	if (varitemDef_t->rectExpData)
	{
		Load_Here(varitemDef_t->rectExpData, varrectData_t, 3);
		Load_rectData_t(true);
	}
	Load_Expression(&varitemDef_t->visibleExp);
	Load_Expression(&varitemDef_t->forecolorAExp);
	if (varitemDef_t->onEvent)
	{
		Load_Here(varitemDef_t->onEvent, varGenericEventHandler, 3);
		Load_GenericEventHandler(true);
	}
	if (varitemDef_t->animInfo)
	{
		Load_Here(varitemDef_t->animInfo, varUIAnimInfo, 3);
		Load_UIAnimInfo(true);
	}
}

// one element of 005451D0 Load_itemDef_ptrArray  ui/ui_shared_load_db.h:8876, inlined
static inline void Load_itemDef_ptr(bool)
{
	if (!Load_Stream(false, varitemDef_ptr, sizeof(*varitemDef_ptr)) || !*varitemDef_ptr)
		return;
	Load_Here(*varitemDef_ptr, varitemDef_t, 7);
	Load_itemDef_t(true);
}
// 00545260  ui/ui_shared_load_db.h:8917 (140202A80)
void Load_menuDef_t(bool)
{
	if (!Load_Stream(true, varmenuDef_t, sizeof(*varmenuDef_t)))
		return;
	DB_PushStreamPos(XFILE_BLOCK_VIRTUAL);
	Load_Window(&varmenuDef_t->window);
	Load_Name(&varmenuDef_t->font);
	if (varmenuDef_t->onEvent)
	{
		Load_Here(varmenuDef_t->onEvent, varGenericEventHandler, 3);
		Load_GenericEventHandler(true);
	}
	if (varmenuDef_t->onKey)
	{
		Load_Here(varmenuDef_t->onKey, varItemKeyHandler, 3);
		Load_ItemKeyHandler(true);
	}
	Load_Expression(&varmenuDef_t->visibleExp);
	Load_Name(&varmenuDef_t->allowedBinding);
	Load_Name(&varmenuDef_t->soundName);
	Load_Expression(&varmenuDef_t->rectXExp);
	Load_Expression(&varmenuDef_t->rectYExp);
	if (varmenuDef_t->items)
	{
		Load_Here(varmenuDef_t->items, varitemDef_ptr, 3);
		Load_Array(true, varitemDef_ptr, varmenuDef_t->itemCount, Load_itemDef_ptr);
	}
	DB_PopStreamPos();
}
#endif
