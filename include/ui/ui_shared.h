// ui/ui_shared.h, Store build: menus and their items as the .menu parser (ui_shared_obj.cpp) builds them. Types and
// offsets: the server's PDB, laid out for x64 (tools/pdb/layout64.py), which the parsers' stores agree with.
#pragma once
#ifdef T6_STORE
#include <cstddef>
#include <cstdint>

#include "qcommon/qcommon.h"
#include "ui/ui.h"

struct Material;
struct itemDef_s;
struct menuDef_t;
struct profileMultiDef_s;
struct GenericEventScript;
struct animParamsDef_t;

struct ExpressionStatement
{
	char *filename;
	int line;
	int numRpn;
	void *rpn;
};

static_assert(sizeof(ExpressionStatement) == 0x18 && offsetof(ExpressionStatement, numRpn) == 0xC &&
              offsetof(ExpressionStatement, rpn) == 0x10, "ExpressionStatement");

// the tree of an event's script
struct ScriptCondition
{
	bool fireOnTrue;
	int constructID;
	int blockID;
	ScriptCondition *next;
};
struct GenericEventScript
{
	ScriptCondition *prerequisites;
	ExpressionStatement condition;
	int type;  // 3: an else
	bool fireOnTrue;
	const char *action;
	int blockID;
	int constructID;
	GenericEventScript *next;
};
static_assert(sizeof(GenericEventScript) == 0x40 && offsetof(GenericEventScript, blockID) == 0x30, "GenericEventScript");

struct GenericEventHandler
{
	const char *name;
	GenericEventScript *eventScript;
	GenericEventHandler *next;
};
struct ItemKeyHandler
{
	int key;
	GenericEventScript *keyScript;
	ItemKeyHandler *next;
};

struct rectDef_s
{
	float x, y, w, h;
	int horzAlign, vertAlign;
};

struct windowDef_t
{
	const char *name;
	rectDef_s rect;
	rectDef_s rectClient;
	const char *group;
	unsigned char style;
	unsigned char border;
	unsigned char modal;
	unsigned char frameSides;
	float frameTexSize;
	float frameSize;
	int ownerDraw;
	int ownerDrawFlags;
	float borderSize;
	int staticFlags;
	int dynamicFlags[1];  // by UIContextIndex_t
	int nextTime;
	vec4_t foreColor;
	vec4_t backColor;
	vec4_t borderColor;
	vec4_t outlineColor;
	float rotation;
	Material *background;
};
static_assert(sizeof(windowDef_t) == 0xB0 && offsetof(windowDef_t, background) == 0xA8, "windowDef_t");

// names made up: the bits of staticFlags and dynamicFlags the parsers and scripts set, after the keyword of each
enum
{
	WINDOW_DECORATION = 0x100000,
	WINDOW_HORIZONTAL = 0x200000,
	WINDOW_AUTOWRAPPED = 0x800000,
	WINDOW_POPUP = 0x1000000,
	WINDOW_OUT_OF_BOUNDS_CLICK = 0x2000000,
	WINDOW_LEGACY_SPLIT_SCREEN_SCALE = 0x4000000,
	WINDOW_ALLOW_SIGN_IN = 0x8000000,
	WINDOW_HIDDEN_DURING_FLASHBANG = 0x10000000,
	WINDOW_HIDDEN_DURING_SCOPE = 0x20000000,
	WINDOW_HIDDEN_DURING_UI = 0x40000000,

	WINDOW_HAS_FOCUS = 0x2,
	WINDOW_VISIBLE = 0x4,
	WINDOW_FADING_OUT = 0x10,
	WINDOW_FADING_IN = 0x20,
	WINDOW_BACKCOLOR_SET = 0x8000,
	WINDOW_FORECOLOR_SET = 0x10000,
};

enum
{
	WINDOW_LB_LEFTARROW = 0x100,
	WINDOW_LB_RIGHTARROW = 0x200,
	WINDOW_LB_THUMB = 0x400,
	WINDOW_LB_PGUP = 0x800,
	WINDOW_LB_PGDN = 0x1000,
	WINDOW_LB_MASK = 0x1F00,
};

struct scrollInfo_s
{
	int nextScrollTime;
	int nextAdjustTime;
	int adjustValue;
	int scrollKey;
	float xStart;
	float yStart;
	itemDef_s *item;
	int scrollDir;
};
static_assert(offsetof(scrollInfo_s, item) == 0x18 && sizeof(scrollInfo_s) == 0x28, "scrollInfo_s");

struct MenuCell
{
	int type;
	int maxChars;
	char *stringValue;
};
struct MenuRow
{
	MenuCell *cells;
	char *eventName;
	char *onFocusEventName;
	bool disableArg;
	int status;
	int name;
};
static_assert(sizeof(MenuCell) == 0x10 && sizeof(MenuRow) == 0x28, "MenuRow");

struct columnInfo_s
{
	int elementStyle;
	int maxChars;
	rectDef_s rect;
};
struct listBoxDef_s
{
	int mousePos;
	int cursorPos[1];
	int startPos[1];
	int endPos[1];
	int drawPadding;
	float elementWidth;
	float elementHeight;
	int numColumns;
	float special;  // the feeder
	columnInfo_s columnInfo[16];
	int notselectable;
	int noScrollBars;
	int usePaging;
	vec4_t selectBorder;
	vec4_t disableColor;
	vec4_t focusColor;
	vec4_t elementHighlightColor;
	vec4_t elementBackgroundColor;
	Material *selectIcon;
	Material *backgroundItemListbox;
	Material *highlightTexture;
	int noBlinkingHighlight;
	MenuRow *rows;
	int maxRows;
	int rowCount;
};
static_assert(sizeof(listBoxDef_s) == 0x2B0 && offsetof(listBoxDef_s, notselectable) == 0x224, "listBoxDef_s");

// the lists of a multi: dvars' and profiles' have the same layout
struct multiDef_s
{
	const char *dvarList[32];
	const char *dvarStr[32];
	float dvarValue[32];
	int count;
	int actionOnEnterPressOnly;
	int strDef;
};
static_assert(sizeof(multiDef_s) == 0x290 && offsetof(multiDef_s, count) == 0x280, "multiDef_s");
struct profileMultiDef_s
{
	const char *profileVarList[32];
	const char *profileVarStr[32];
	float profileVarValue[32];
	int count;
	int actionOnEnterPressOnly;
	int strDef;
};
static_assert(sizeof(profileMultiDef_s) == 0x290, "profileMultiDef_s");
struct editFieldDef_s
{
	int cursorPos[1];
	float minVal;
	float maxVal;
	float defVal;
	float range;
	int maxChars;
	int maxCharsGotoNext;
	int maxPaintChars;
	int paintOffset;
};
struct gameMsgDef_s
{
	int gameMsgWindowIndex;
	int gameMsgWindowMode;
};
struct enumDvarDef_s
{
	const char *enumDvarName;
};
union focusDefData_t
{
	listBoxDef_s *listBox;
	multiDef_s *multi;
	profileMultiDef_s *profileMulti;
	editFieldDef_s *editField;
	enumDvarDef_s *enumDvar;
	void *data;
};
struct focusItemDef_s
{
	const char *mouseEnterText;
	const char *mouseExitText;
	const char *mouseEnter;
	const char *mouseExit;
	ItemKeyHandler *onKey;
	focusDefData_t focusTypeData;
};
union textDefData_t
{
	focusItemDef_s *focusItemDef;
	gameMsgDef_s *gameMsgDef;
	void *data;
};
struct textExp_s
{
	ExpressionStatement textExp;
};
struct textDef_s
{
	rectDef_s textRect[1];
	int alignment;
	int fontEnum;
	int itemFlags;
	int textAlignMode;
	float textalignx;
	float textaligny;
	float textscale;
	float textpadding;
	int textStyle;
	vec4_t fontColor;
	vec4_t glowColor;
	vec4_t shadowColor;
	float fontBlur;
	float glowSize;
	float shadowSize;
	float shadowOffset[2];
	const char *text;
	textExp_s *textExpData;
	textDefData_t textTypeData;
};
static_assert(sizeof(textDef_s) == 0x98 && offsetof(textDef_s, text) == 0x80, "textDef_s");

struct imageDef_s
{
	ExpressionStatement materialExp;
};
struct ownerDrawDef_s
{
	ExpressionStatement dataExp;
};
union itemDefData_t
{
	textDef_s *textDef;
	imageDef_s *imageDef;
	focusItemDef_s *blankButtonDef;
	ownerDrawDef_s *ownerDrawDef;
	void *data;
};
struct animParamsDef_t
{
	const char *name;
	rectDef_s rectClient;
	float borderSize;
	vec4_t foreColor;
	vec4_t backColor;
	vec4_t borderColor;
	vec4_t outlineColor;
	float textScale;
	float rotation;
	GenericEventHandler *onEvent;
};
struct UIAnimInfo
{
	int animStateCount;
	animParamsDef_t **animStates;
	animParamsDef_t currentAnimState;
	animParamsDef_t nextAnimState;
	int animating;
	int animStartTime;
	int animDuration;
};
struct rectData_s
{
	ExpressionStatement rectXExp;
	ExpressionStatement rectYExp;
	ExpressionStatement rectWExp;
	ExpressionStatement rectHExp;
};
static_assert(sizeof(rectData_s) == 0x60, "rectData_s");
struct itemDef_s
{
	windowDef_t window;
	int type;
	int dataType;  // the type typeData was made for (Item_ValidateTypeData)
	int imageTrack;
	const char *dvar;
	const char *profileVar;
	const char *dvarTest;
	const char *enableDvar;
	int dvarFlags;
	itemDefData_t typeData;
	menuDef_t *parent;
	rectData_s *rectExpData;
	ExpressionStatement visibleExp;
	uint64_t showBits;
	uint64_t hideBits;
	ExpressionStatement forecolorAExp;
	int ui3dWindowId;
	GenericEventHandler *onEvent;
	UIAnimInfo *animInfo;
};
static_assert(sizeof(itemDef_s) == 0x158 && offsetof(itemDef_s, typeData) == 0xE8 && offsetof(itemDef_s, onEvent) == 0x148,
              "itemDef_s");

// itemDef_s::type: the ones whose names their widgets give away; the rest of the numbers are used as they are
enum
{
	ITEM_TYPE_IMAGE = 2,  // names made up from here on, after what each one's data is
	ITEM_TYPE_LISTBOX = 4,
	ITEM_TYPE_OWNERDRAW = 6,
	ITEM_TYPE_MULTI = 10,
	ITEM_TYPE_DVARENUM = 11,
	ITEM_TYPE_GAME_MESSAGE_WINDOW = 15,
	ITEM_TYPE_PROFILE_MULTI = 0x16,
	ITEM_TYPE_BLANK_BUTTON = 0x15,  // name made up: its data is the focusItemDef_s itself
};

static_assert(offsetof(itemDef_s, rectExpData) == 0xF8 && offsetof(itemDef_s, visibleExp) == 0x100 &&
              offsetof(itemDef_s, animInfo) == 0x150 && offsetof(textDef_s, textExpData) == 0x88, "item expressions");
static_assert(sizeof(animParamsDef_t) == 0x78 && offsetof(animParamsDef_t, textScale) == 0x64 &&
              offsetof(UIAnimInfo, currentAnimState) == 0x10 && offsetof(UIAnimInfo, nextAnimState) == 0x88,
              "animation states");

struct menuDef_t
{
	windowDef_t window;
	const char *font;
	int fullScreen;
	int ui3dWindowId;
	int itemCount;
	int fontIndex;
	int cursorItem[1];
	int fadeCycle;
	int priority;
	float fadeClamp;
	float fadeAmount;
	float fadeInAmount;
	float blurRadius;
	int openSlideSpeed;
	int closeSlideSpeed;
	int openSlideDirection;
	int closeSlideDirection;
	rectDef_s initialRectInfo;
	int openFadingTime;
	int closeFadingTime;
	int fadeTimeCounter;
	int slideTimeCounter;
	GenericEventHandler *onEvent;
	ItemKeyHandler *onKey;
	ExpressionStatement visibleExp;
	uint64_t showBits;
	uint64_t hideBits;
	const char *allowedBinding;
	const char *soundName;
	int imageTrack;
	int control;
	vec4_t focusColor;
	vec4_t disableColor;
	ExpressionStatement rectXExp;
	ExpressionStatement rectYExp;
	itemDef_s **items;
};
static_assert(sizeof(menuDef_t) == 0x1C8 && offsetof(menuDef_t, onEvent) == 0x120 && offsetof(menuDef_t, items) == 0x1C0,
              "menuDef_t");

struct pc_token_s
{
	int type;
	int subtype;
	int intvalue;
	float floatvalue;
	char string[1024];
};
enum { PC_NUMBER = 3 };  // pc_token_s::type

// botlib/l_precomp.cpp
int PC_ReadTokenHandle(int handle, pc_token_s *token);
// ui_shared_obj.cpp
void PC_SourceError(int handle, char *format, ...);
int PC_Float_Expression_Parse(int handle, float *f);
int PC_Int_Expression_Parse(int handle, int *i);
int PC_Float_Parse(int handle, float *f);
int PC_Color_Parse(int handle, vec4_t *c);
int PC_Int_Parse(int handle, int *i);
int PC_UChar_Parse(int handle, unsigned char *i);
int PC_Rect_Parse(int handle, rectDef_s *r);
int PC_Script_Parse(int handle, const char **out);
int PC_EventScript_Parse(int handle, GenericEventScript **baseScript);
int WindowParse_frame(windowDef_t *window, int handle);
void Item_ValidateTypeData(itemDef_s *item, int handle);
// gfx_d3d/r_material.cpp
Material *Material_RegisterHandle(const char *name, int imageTrack, bool errorIfMissing, int waitTime);
// ui_utils.cpp
struct stringDef_s
{
	stringDef_s *next;
	const char *str;
};
static_assert(sizeof(stringDef_s) == 0x10 && offsetof(stringDef_s, str) == 8, "stringDef_s");
int Item_GetCursorPosOffset(UIContextIndex_t contextIndex, itemDef_s *item, const char *text, int delta);
void Menu_UpdatePosition(UIContextIndex_t contextIndex, menuDef_t *menu);
char *UI_GetBusyDotsIndicator();
const char *String_Alloc(const char *p);
// ui_shared.cpp
int String_Parse(const char **p, char *out, int len);
menuDef_t *Menu_GetFocused(UiContext *dc);
menuDef_t *Menus_FindByName(const UiContext *dc, const char *p);
void Menus_Close(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu);
int Menus_OpenByName(LocalClientNum_t localClientNum, UiContext *dc, const char *p);
int Menu_ItemsMatchingGroup(menuDef_t *menu, const char *name);
int Command_Parse(const char **p, char *out, int len);
int Menus_FindIndexByHash(const UiContext *dc, unsigned int hash);
int Menus_OpenImmediateByName(LocalClientNum_t localClientNum, UiContext *dc, const char *p);
void Item_RunScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char *s);
void Menus_Open(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu);
itemDef_s *Menu_FindItemByName(menuDef_t *menu, const char *p);
itemDef_s *Menu_FindFirstFocusableItemByName(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu,
                                             const char *p);
int Menu_HandleMouseMove(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu);
animParamsDef_t *Item_FindStateByName(itemDef_s *item, const char *p);
void Item_AnimateToState(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, animParamsDef_t *state,
                         int milliseconds, bool useSystemTime);
void UI_AnimateItemInternal(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu, const char *itemName,
                            const char *newStateName, int milliseconds, bool reverse);
int Item_SetFocus(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, float x, float y);
void Item_SetColor(UIContextIndex_t contextIndex, itemDef_s *item, const char *name, const vec4_t &color);
int Rect_ContainsPoint(UIContextIndex_t contextIndex, const rectDef_s *rect, float x, float y);
int Item_ListBox_MaxScroll(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item);
float Item_ListBox_ThumbPosition(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item);
void Item_ListBox_Page(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item, int max,
                       int scrollmax, int viewmax, int delta);
int Item_ListBox_Viewmax(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item);
void Item_ListBox_SetCursorPos(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item,
                               int startPos, int viewmax, int cursorPos);
// ui_utils.cpp
int Item_IsVisible(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item);
int Item_EnableShowViaDvar(const itemDef_s *item, int flag);
// ui_localvars.cpp
bool UILocalVar_FindLocation(UILocalVarContext *context, const char *name, unsigned int *hash);
const UILocalVar *UILocalVar_FindOrCreate(UILocalVarContext *context, const char *name);
void UILocalVar_SetString(const UILocalVar *var, const char *s);
itemDef_s *Menu_GetMatchingItemByNumber(menuDef_t *menu, int index, const char *name);
void Menu_HandleKey(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu, int key, int down);
int Menu_CheckOnKey(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu, int key);
itemDef_s *Menu_FocusFirstSelectableItem(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu);
void Item_TextField_BeginEdit(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item);
void Item_RunSingleEventScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item,
                               GenericEventScript *script);
bool RemoveMenuFromBlurStack(LocalClientNum_t localClientNum, UiContext *dc, const char *menuName);
// ui_feeders.cpp
bool UI_FeederData(LocalClientNum_t localClientNum, itemDef_s *item, const char *key, const char **stringResult,
                   float *floatResult);
int UI_FeederCount(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, float feederID, listBoxDef_s *listPtr);
void UI_FeederSelection(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, float feederID, int index);
// universal/com_memory.cpp: the server's also takes a name and a type for its memory report
void *Hunk_AllocAlign(int size, int alignment);

// ui_utils.cpp, inline in the Store: an item's data by the type it was made for
static inline bool Item_IsTextDefType(const itemDef_s *item)
{
	switch (item->dataType)
	{
	case 1: case 3: case 4: case 5: case 7: case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15:
	case 16: case 18: case 20: case 22:
		return true;
	default:
		return false;
	}
}
static inline textDef_s *Item_GetTextDef(itemDef_s *item)
{
	return Item_IsTextDefType(item) ? item->typeData.textDef : nullptr;
}
static inline bool Item_IsFocusDefType(const itemDef_s *item)  // ui_utils.cpp (inlined)
{
	switch (item->dataType)
	{
	case 3: case 4: case 5: case 7: case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 16: case 19:
	case 20: case 21: case 22: case 30:
		return true;
	default:
		return false;
	}
}

static inline focusItemDef_s *Item_GetFocusItemDef(itemDef_s *item)
{
	if (item->dataType == ITEM_TYPE_BLANK_BUTTON)
		return item->typeData.blankButtonDef;
	switch (item->dataType)
	{
	case 3: case 4: case 5: case 7: case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 16: case 19:
	case 20: case 22: case 30:
		return item->typeData.textDef->textTypeData.focusItemDef;
	default:
		return nullptr;
	}
}
static inline listBoxDef_s *Item_GetListBoxDef(itemDef_s *item)
{
	return item->dataType == ITEM_TYPE_LISTBOX
	    ? item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.listBox : nullptr;
}
static inline editFieldDef_s *Item_GetEditFieldDef(itemDef_s *item)
{
	switch (item->dataType)
	{
	case 5: case 7: case 8: case 9: case 12: case 13: case 14: case 16: case 30:
		return item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.editField;
	default:
		return nullptr;
	}
}
#endif
