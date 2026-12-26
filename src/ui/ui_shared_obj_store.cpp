// ui/ui_shared_obj.cpp, Store build: the .menu parser's handler for each keyword. The keyword tables name them: 1409018A0
// for menuDef, 140901BC0 for itemDef, rows of {keyword, handler}. Each comment gives the server's address and the Store
// MP's. Where the Store folded two identical handlers into one, only the first is here.
#define T6_SOURCE "ui/ui_shared_obj.cpp"
#ifdef T6_STORE
#include <stdlib.h>
#include "gfx_d3d/r_store_local.h"
#include "universal/q_shared.h"
#include "ui/ui_shared.h"

#define PC_ERROR(handle, format, ...) PC_SourceError(handle, const_cast<char *>(format), ##__VA_ARGS__)

// The value after the token already read: a parenthesised expression, or a number with an optional minus sign.
// 00738200  ui/ui_shared_obj.cpp:263 (140430D30)
int PC_Float_Parse(int handle, float *f)
{
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token))
		return 0;
	if (token.string[0] == '(')
		return PC_Float_Expression_Parse(handle, f);
	bool negative = false;
	if (token.string[0] == '-')
	{
		if (!PC_ReadTokenHandle(handle, &token))
			return 0;
		negative = true;
	}
	if (token.type != PC_NUMBER)
	{
		PC_SourceError(handle, const_cast<char *>("expected float but found %s\n"), token.string);
		return 0;
	}
	*f = negative ? -token.floatvalue : token.floatvalue;
	return 1;
}

// 007382D0  ui/ui_shared_obj.cpp:397 (140431060)
int PC_Color_Parse(int handle, vec4_t *c)
{
	for (int i = 0; i < 4; ++i)
		if (!PC_Float_Parse(handle, &c->v[i]))
			return 0;
	return 1;
}

// 007383D0  ui/ui_shared_obj.cpp:414 (140431150)
int PC_Int_Parse(int handle, int *i)
{
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token))
		return 0;
	if (token.string[0] == '(')
		return PC_Int_Expression_Parse(handle, i);
	bool negative = false;
	if (token.string[0] == '-')
	{
		if (!PC_ReadTokenHandle(handle, &token))
			return 0;
		negative = true;
	}
	if (token.type != PC_NUMBER)
	{
		PC_SourceError(handle, const_cast<char *>("expected integer but found %s\n"), token.string);
		return 0;
	}
	*i = negative ? -token.intvalue : token.intvalue;
	return 1;
}

// name made up (140431200): inline in the server's ItemParse_border (00738780)
int PC_UChar_Parse(int handle, unsigned char *i)
{
	int value;
	if (!PC_Int_Parse(handle, &value))
		return 0;
	if (static_cast<unsigned int>(value) >= 0x100)
	{
		PC_SourceError(handle, const_cast<char *>("expect int value between 0 and 255, but got '%d'\n"), value);
		return 0;
	}
	*i = static_cast<unsigned char>(value);
	return 1;
}

// The next token as a string that stays; 0 at the end of the file.
static inline int PC_String_Parse(int handle, const char **out)
{
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token))
		return 0;
	*out = String_Alloc(token.string);
	return 1;
}

// The material the next token names, in lower case, or the default one.
static inline Material *RegisterMaterial(const char *token, int imageTrack)
{
	char name[64];
	const char *src = String_Alloc(token);
	if (!src)
		return rgp.defaultMaterial;
	int i = 0;
	while (i < 64 && (name[i] = src[i]))
		++i;
	name[63] = 0;
	for (char *c = name; *c; ++c)
		if (*c >= 'A' && *c <= 'Z')
			*c += ' ';
	return name[0] ? Material_RegisterHandle(name, imageTrack, true, -1) : rgp.defaultMaterial;
}
static inline int PC_Material_Parse(int handle, int imageTrack, Material **out)
{
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token))
		return 0;
	*out = RegisterMaterial(token.string, imageTrack);
	return 1;
}

// A handler for an event of a menu, an item or an animation state, in front of the ones it has.
static inline int ParseEvent(int handle, const char *name, GenericEventHandler **list)
{
	GenericEventHandler *event = static_cast<GenericEventHandler *>(Hunk_AllocAlign(sizeof(GenericEventHandler), 4));
	event->name = String_Alloc(name);
	event->next = *list;
	*list = event;
	return PC_EventScript_Parse(handle, &event->eventScript);
}
// A handler for a key.
static inline int ParseKey(int handle, int key, ItemKeyHandler **list)
{
	ItemKeyHandler *handler = static_cast<ItemKeyHandler *>(Hunk_AllocAlign(sizeof(ItemKeyHandler), 4));
	handler->key = key;
	if (!PC_EventScript_Parse(handle, &handler->keyScript))
		return 0;
	handler->next = *list;
	*list = handler;
	return 1;
}
static inline listBoxDef_s *ValidListBox(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	return Item_GetListBoxDef(item);
}

// 007354A0  ui/ui_shared_obj.cpp:1345 (140432AE0)
int MenuParse_name(menuDef_t *menu, int handle)
{
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token))
		return 0;
	const char *name = String_Alloc(token.string);
	menu->window.name = name;
	for (char *c = const_cast<char *>(name); *c; ++c)
		if (*c >= 'A' && *c <= 'Z')
			*c += ' ';
	return 1;
}

// 007386C0  ui/ui_shared_obj.cpp:1354 (140432B50)
int MenuParse_fullscreen(menuDef_t *menu, int handle)
{
	return PC_Int_Parse(handle, &menu->fullScreen);
}

// 007386E0  ui/ui_shared_obj.cpp:1360 (140432B60)
int MenuParse_rect(menuDef_t *menu, int handle)
{
	const int result = PC_Rect_Parse(handle, &menu->window.rect);
	menu->initialRectInfo = menu->window.rect;
	return result;
}

// 00738730  ui/ui_shared_obj.cpp:1368 (140432BA0)
int MenuParse_style(menuDef_t *menu, int handle)
{
	return PC_UChar_Parse(handle, &menu->window.style);
}

// 00735990  ui/ui_shared_obj.cpp:1519 (1404330D0)
int MenuParse_onFocus(menuDef_t *menu, int handle)
{
	return ParseEvent(handle, "onFocus", &menu->onEvent);
}

// 007359D0  ui/ui_shared_obj.cpp:1531 (140433130)
int MenuParse_leaveFocus(menuDef_t *menu, int handle)
{
	return ParseEvent(handle, "leaveFocus", &menu->onEvent);
}

// 00735A10  ui/ui_shared_obj.cpp:1543 (140433190)
int MenuParse_onOpen(menuDef_t *menu, int handle)
{
	return ParseEvent(handle, "onOpen", &menu->onEvent);
}

// 00735A50  ui/ui_shared_obj.cpp:1556 (1404331F0)
int MenuParse_onClose(menuDef_t *menu, int handle)
{
	return ParseEvent(handle, "onClose", &menu->onEvent);
}

// 00735A90  ui/ui_shared_obj.cpp:1568 (140433250)
int MenuParse_onESC(menuDef_t *menu, int handle)
{
	return ParseEvent(handle, "onESC", &menu->onEvent);
}

// 00738780  ui/ui_shared_obj.cpp:1636 (140433550)
int MenuParse_border(menuDef_t *menu, int handle)
{
	return PC_UChar_Parse(handle, &menu->window.border);
}

// 007387D0  ui/ui_shared_obj.cpp:1642 (140433560)
int MenuParse_borderSize(menuDef_t *menu, int handle)
{
	return PC_Float_Parse(handle, &menu->window.borderSize);
}

// 007387F0  ui/ui_shared_obj.cpp:1648 (140433570)
int MenuParse_backcolor(menuDef_t *menu, int handle)
{
	return PC_Color_Parse(handle, &menu->window.backColor);
}

// 00738810  ui/ui_shared_obj.cpp:1654 (140433580)
int MenuParse_forecolor(menuDef_t *menu, int handle)
{
	const int result = PC_Color_Parse(handle, &menu->window.foreColor);
	if (!result)
		return 0;
	menu->window.dynamicFlags[0] |= WINDOW_FORECOLOR_SET;
	return 1;
}

// 00738850  ui/ui_shared_obj.cpp:1667 (1404335C0)
int MenuParse_bordercolor(menuDef_t *menu, int handle)
{
	return PC_Color_Parse(handle, &menu->window.borderColor);
}

// 00738870  ui/ui_shared_obj.cpp:1673 (1404335D0)
int MenuParse_focuscolor(menuDef_t *menu, int handle)
{
	return PC_Color_Parse(handle, &menu->focusColor);
}

// 00738890  ui/ui_shared_obj.cpp:1679 (1404335E0)
int MenuParse_disablecolor(menuDef_t *menu, int handle)
{
	return PC_Color_Parse(handle, &menu->disableColor);
}

// 007388B0  ui/ui_shared_obj.cpp:1685 (1404335F0)
int MenuParse_outlinecolor(menuDef_t *menu, int handle)
{
	return PC_Color_Parse(handle, &menu->window.outlineColor);
}

// 00735CA0  ui/ui_shared_obj.cpp:1691 (140433600)
int MenuParse_background(menuDef_t *menu, int handle)
{
	return PC_Material_Parse(handle, menu->imageTrack, &menu->window.background);
}

// 00738900  ui/ui_shared_obj.cpp:1718 (1404337B0)
int MenuParse_ownerdraw(menuDef_t *menu, int handle)
{
	return PC_Int_Parse(handle, &menu->window.ownerDraw);
}

// 007388D0  ui/ui_shared_obj.cpp:1706 (1404336E0)
int MenuParse_ownerdrawFlag(menuDef_t *menu, int handle)
{
	int i;
	if (!PC_Int_Parse(handle, &i))
		return 0;
	menu->window.ownerDrawFlags |= i;
	return 1;
}

// 00735D40  ui/ui_shared_obj.cpp:1725 (1404337C0)
int MenuParse_popup(menuDef_t *menu, int)
{
	menu->window.staticFlags |= WINDOW_POPUP;
	return 1;
}

// name made up (1404337D0): the handler of outOfBoundsClick; the server has none by that name
int MenuParse_outOfBoundsClick(menuDef_t *menu, int)
{
	menu->window.staticFlags |= WINDOW_OUT_OF_BOUNDS_CLICK;
	return 1;
}

// 00735D80  ui/ui_shared_obj.cpp:1745 (1404337E0)
int MenuParse_soundLoop(menuDef_t *menu, int handle)
{
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token))
		return 0;
	if (token.string[0])
		menu->soundName = String_Alloc(token.string);
	return 1;
}

// 00738920  ui/ui_shared_obj.cpp:1759 (140433830)
int MenuParse_fadeClamp(menuDef_t *menu, int handle)
{
	return PC_Float_Parse(handle, &menu->fadeClamp);
}

// 00738940  ui/ui_shared_obj.cpp:1765 (140433840)
int MenuParse_fadeAmount(menuDef_t *menu, int handle)
{
	return PC_Float_Parse(handle, &menu->fadeAmount);
}

// 00738960  ui/ui_shared_obj.cpp:1771 (140433850)
int MenuParse_fadeInAmount(menuDef_t *menu, int handle)
{
	return PC_Float_Parse(handle, &menu->fadeInAmount);
}

// 00738980  ui/ui_shared_obj.cpp:1777 (140433860)
int MenuParse_fadeCycle(menuDef_t *menu, int handle)
{
	return PC_Int_Parse(handle, &menu->fadeCycle);
}

// 00736130  ui/ui_shared_obj.cpp:1907 (140433DB0)
int MenuParse_execKey(menuDef_t *menu, int handle)
{
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token))
		return 0;
	return ParseKey(handle, static_cast<unsigned char>(token.string[0]), &menu->onKey);
}

// 007389A0  ui/ui_shared_obj.cpp:1931 (140433E30)
int MenuParse_execKeyInt(menuDef_t *menu, int handle)
{
	int key;
	if (!PC_Int_Parse(handle, &key))
		return 0;
	return ParseKey(handle, key, &menu->onKey);
}

// 00738A10  ui/ui_shared_obj.cpp:1953 (140433F20)
int MenuParse_blurWorld(menuDef_t *menu, int handle)
{
	if (!PC_Float_Parse(handle, &menu->blurRadius))
		return 0;
	if (menu->blurRadius >= 0.0f)
		return 1;
	PC_SourceError(handle, const_cast<char *>("blur must be >= 0; %g is invalid"), menu->blurRadius);
	return 0;
}

// 007361D0  ui/ui_shared_obj.cpp:1978 (140433F80)
int MenuParse_legacySplitScreenScale(menuDef_t *menu, int)
{
	menu->window.staticFlags |= WINDOW_LEGACY_SPLIT_SCREEN_SCALE;
	return 1;
}

// 00736220  ui/ui_shared_obj.cpp:1984 (140433F90)
int MenuParse_hiddenDuringScope(menuDef_t *menu, int)
{
	menu->window.staticFlags |= WINDOW_HIDDEN_DURING_SCOPE;
	return 1;
}

// 00736270  ui/ui_shared_obj.cpp:1990 (140433FA0)
int MenuParse_hiddenDuringFlashbang(menuDef_t *menu, int)
{
	menu->window.staticFlags |= WINDOW_HIDDEN_DURING_FLASHBANG;
	return 1;
}

// 007362C0  ui/ui_shared_obj.cpp:1996 (140433FB0)
int MenuParse_hiddenDuringUI(menuDef_t *menu, int)
{
	menu->window.staticFlags |= WINDOW_HIDDEN_DURING_UI;
	return 1;
}

// 00736310  ui/ui_shared_obj.cpp:2002 (140433FC0)
int MenuParse_allowedBinding(menuDef_t *menu, int handle)
{
	if (menu->allowedBinding)
		PC_ERROR(handle, "Only one 'allowedBinding' is supported");  // and the new one is used
	return PC_String_Parse(handle, &menu->allowedBinding);
}

// 00736390  ui/ui_shared_obj.cpp:2009 (140434040)
int MenuParse_allowSignIn(menuDef_t *menu, int)
{
	menu->window.staticFlags |= WINDOW_ALLOW_SIGN_IN;
	return 1;
}

// 00738A90  ui/ui_shared_obj.cpp:2015 (140434050)
int MenuParse_ui3dWindowId(menuDef_t *menu, int handle)
{
	return PC_Int_Parse(handle, &menu->ui3dWindowId);
}

// 00738AB0  ui/ui_shared_obj.cpp:2020 (140434060)
int MenuParse_priority(menuDef_t *menu, int handle)
{
	return PC_Int_Parse(handle, &menu->priority);
}

// 00738AE0  ui/ui_shared_obj.cpp:2033 (140434130)
int MenuParse_openSlideSpeed(menuDef_t *menu, int handle)
{
	int i;
	if (!PC_Int_Parse(handle, &i))
		return 0;
	if (i <= 0)
	{
		PC_SourceError(handle, const_cast<char *>("openSlideSpeed cannot be negative or zero; %i is invalid"), i);
		return 0;
	}
	menu->openSlideSpeed = i;
	return 1;
}

// 00738B30  ui/ui_shared_obj.cpp:2054 (140434210)
int MenuParse_closeSlideSpeed(menuDef_t *menu, int handle)
{
	int i;
	if (!PC_Int_Parse(handle, &i))
		return 0;
	if (i <= 0)
	{
		PC_SourceError(handle, const_cast<char *>("closeSlideSpeed cannot be negative or zero; %i is invalid"), i);
		return 0;
	}
	menu->closeSlideSpeed = i;
	return 1;
}

// 00738B80  ui/ui_shared_obj.cpp:2075 (1404342F0)
int MenuParse_openSlideDirection(menuDef_t *menu, int handle)
{
	int i;
	if (!PC_Int_Parse(handle, &i))
		return 0;
	if (static_cast<unsigned int>(i) >= 4)
	{
		PC_SourceError(handle, const_cast<char *>("openSlideDirection must be between 0 and 3. %i is invalid"), i);
		return 0;
	}
	menu->openSlideDirection = i;
	return 1;
}

// 00738BD0  ui/ui_shared_obj.cpp:2096 (1404343E0)
int MenuParse_closeSlideDirection(menuDef_t *menu, int handle)
{
	int i;
	if (!PC_Int_Parse(handle, &i))
		return 0;
	if (static_cast<unsigned int>(i) >= 4)
	{
		PC_SourceError(handle, const_cast<char *>("closeSlideDirection must be between 0 and 3. %i is invalid"), i);
		return 0;
	}
	menu->closeSlideDirection = i;
	return 1;
}

// 00738C20  ui/ui_shared_obj.cpp:2117 (1404344D0)
int MenuParse_openFadingTime(menuDef_t *menu, int handle)
{
	int i;
	if (!PC_Int_Parse(handle, &i))
		return 0;
	if (i <= 0)
	{
		PC_SourceError(handle, const_cast<char *>("openFadingTime cannot be negative or zero; %i is invalid"), i);
		return 0;
	}
	menu->openFadingTime = i;
	return 1;
}

// 00738C70  ui/ui_shared_obj.cpp:2138 (1404345B0)
int MenuParse_closeFadingTime(menuDef_t *menu, int handle)
{
	int i;
	if (!PC_Int_Parse(handle, &i))
		return 0;
	if (i <= 0)
	{
		PC_SourceError(handle, const_cast<char *>("closeFadingTime cannot be negative or zero; %i is invalid"), i);
		return 0;
	}
	menu->closeFadingTime = i;
	return 1;
}

// 00738CC0  ui/ui_shared_obj.cpp:2159 (140434690)
int MenuParse_control(menuDef_t *menu, int handle)
{
	return PC_Int_Parse(handle, &menu->control);
}

// 0073A230  ui/ui_shared_obj.cpp:2164 (1404346A0)
int MenuParse_frame(menuDef_t *menu, int handle)
{
	return WindowParse_frame(&menu->window, handle);
}

// 00736460  ui/ui_shared_obj.cpp:2268 (1404346B0)
int ItemParse_name(itemDef_s *item, int handle)
{
	return PC_String_Parse(handle, &item->window.name);
}

// 00736510  ui/ui_shared_obj.cpp:2289 (140434760)
int ItemParse_text(itemDef_s *item, int handle)
{
	textDef_s *textDef = Item_GetTextDef(item);
	return PC_String_Parse(handle, &textDef->text);
}

// 00736600  ui/ui_shared_obj.cpp:2314 (140434970)
int ItemParse_textsavegame(itemDef_s *item, int)
{
	textDef_s *textDef = Item_GetTextDef(item);
	textDef->itemFlags |= 1;
	textDef->text = "savegameinfo";
	return 1;
}

// 00736630  ui/ui_shared_obj.cpp:2325 (1404349E0)
int ItemParse_textcinematicsubtitle(itemDef_s *item, int)
{
	textDef_s *textDef = Item_GetTextDef(item);
	textDef->itemFlags |= 2;
	textDef->text = "cinematicsubtitle";
	return 1;
}

// 00736660  ui/ui_shared_obj.cpp:2335 (140434A50)
int ItemParse_group(itemDef_s *item, int handle)
{
	return PC_String_Parse(handle, &item->window.group);
}

// 00738CE0  ui/ui_shared_obj.cpp:2342 (140434AA0)
int ItemParse_rect(itemDef_s *item, int handle)
{
	return PC_Rect_Parse(handle, &item->window.rectClient);
}

// 00738D00  ui/ui_shared_obj.cpp:2349 (140434AB0)
int ItemParse_origin(itemDef_s *item, int handle)
{
	int x, y;
	if (!PC_Int_Parse(handle, &x) || !PC_Int_Parse(handle, &y))
		return 0;
	item->window.rectClient.x += static_cast<float>(x);
	item->window.rectClient.y += static_cast<float>(y);
	return 1;
}

// 007366D0  ui/ui_shared_obj.cpp:2372 (140434BF0)
int ItemParse_decoration(itemDef_s *item, int)
{
	item->window.staticFlags |= WINDOW_DECORATION;
	return 1;
}

// 007366F0  ui/ui_shared_obj.cpp:2383 (140434C00)
int ItemParse_notselectable(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	if (!listPtr)
		return 0;
	if (item->type == ITEM_TYPE_LISTBOX)
		listPtr->notselectable = 1;
	return 1;
}

// 00736730  ui/ui_shared_obj.cpp:2399 (140434C60)
int ItemParse_noScrollBars(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	if (!listPtr)
		return 0;
	if (item->type == ITEM_TYPE_LISTBOX)
		listPtr->noScrollBars = 1;
	return 1;
}

// 00736770  ui/ui_shared_obj.cpp:2415 (140434CC0)
int ItemParse_noBlinkingHighlight(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	if (!listPtr)
		return 0;
	if (item->type == ITEM_TYPE_LISTBOX)
		listPtr->noBlinkingHighlight = 1;
	return 1;
}

// 007367B0  ui/ui_shared_obj.cpp:2432 (140434D20)
int ItemParse_usePaging(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	if (!listPtr)
		return 0;
	if (item->type == ITEM_TYPE_LISTBOX)
		listPtr->usePaging = 1;
	return 1;
}

// 007367F0  ui/ui_shared_obj.cpp:2449 (140434D80)
int ItemParse_autowrapped(itemDef_s *item, int)
{
	item->window.staticFlags |= WINDOW_AUTOWRAPPED;
	return 1;
}

// 00736810  ui/ui_shared_obj.cpp:2460 (140434D90)
int ItemParse_horizontalscroll(itemDef_s *item, int)
{
	item->window.staticFlags |= WINDOW_HORIZONTAL;
	return 1;
}

// 00738D70  ui/ui_shared_obj.cpp:2471 (140434DA0)
int ItemParse_type(itemDef_s *item, int handle)
{
	if (!PC_Int_Parse(handle, &item->type))
		return 0;
	Item_ValidateTypeData(item, handle);
	return 1;
}

// 00738DB0  ui/ui_shared_obj.cpp:2484 (140434DF0)
int ItemParse_elementwidth(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	return listPtr && PC_Float_Parse(handle, &listPtr->elementWidth);
}

// 00738DF0  ui/ui_shared_obj.cpp:2502 (140434E50)
int ItemParse_elementheight(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	return listPtr && PC_Float_Parse(handle, &listPtr->elementHeight);
}

// 0073A270  ui/ui_shared_obj.cpp:2519 (140434EB0)
int ItemParse_feeder(itemDef_s *item, int handle)
{
	return PC_Float_Parse(handle, &Item_GetListBoxDef(item)->special) != 0;
}

// "border" in the itemDef keyword table (140901D70), separate from MenuParse_border.
int ItemParse_border(itemDef_s *item, int handle)
{
	return PC_UChar_Parse(handle, &item->window.border) != 0;
}

// 00739960  ui/ui_shared_obj.cpp:2896 (140436480)
int ItemParse_bordersize(itemDef_s *item, int handle)
{
	return PC_Float_Parse(handle, &item->window.borderSize) != 0;
}

// 00739980  ui/ui_shared_obj.cpp:3049 (1404369C0)
int ItemParse_ownerdraw(itemDef_s *item, int handle)
{
	const int type = item->dataType;
	if (type != 6 && type != 18 && type != 19 && type != 20)
		PC_ERROR(handle, "ownerdraw does not have a type set\n");
	return PC_Int_Parse(handle, &item->window.ownerDraw) != 0;
}

// 007399C0  ui/ui_shared_obj.cpp:3064 (140436A20)
int ItemParse_align(itemDef_s *item, int handle)
{
	return PC_Int_Parse(handle, &Item_GetTextDef(item)->alignment) != 0;
}

// 007399F0  ui/ui_shared_obj.cpp:3089 (140436AA0)
int ItemParse_textalign(itemDef_s *item, int handle)
{
	textDef_s *textDef = Item_GetTextDef(item);
	if (!PC_Int_Parse(handle, &textDef->textAlignMode))
		return 0;
	const unsigned int mode = textDef->textAlignMode;
	if (mode < 16 && (mode & 3) != 3)
		return 1;
	PC_ERROR(handle, "expected ITEM_ALIGN_* value\n");
	return 0;
}

// 00739A40  ui/ui_shared_obj.cpp:3103 (140436B50)
int ItemParse_textalignx(itemDef_s *item, int handle)
{
	return PC_Float_Parse(handle, &Item_GetTextDef(item)->textalignx) != 0;
}

// 00739A70  ui/ui_shared_obj.cpp:3114 (140436BD0)
int ItemParse_textaligny(itemDef_s *item, int handle)
{
	return PC_Float_Parse(handle, &Item_GetTextDef(item)->textaligny) != 0;
}

// 00739AA0  ui/ui_shared_obj.cpp:3125 (140436C50)
int ItemParse_textscale(itemDef_s *item, int handle)
{
	return PC_Float_Parse(handle, &Item_GetTextDef(item)->textscale) != 0;
}

// 00739AD0  ui/ui_shared_obj.cpp:3135 (140436CD0)
int ItemParse_textpadding(itemDef_s *item, int handle)
{
	return PC_Float_Parse(handle, &Item_GetTextDef(item)->textpadding) != 0;
}

// 00739B00  ui/ui_shared_obj.cpp:3145 (140436D50)
int ItemParse_fontColor(itemDef_s *item, int handle)
{
	textDef_s *textDef = Item_GetTextDef(item);
	for (int i = 0; i < 4; ++i)
		if (!PC_Float_Parse(handle, &textDef->fontColor.v[i]))
			return 0;
	return 1;
}

// 00739BF0  ui/ui_shared_obj.cpp:3158 (140436E10)
int ItemParse_glowColor(itemDef_s *item, int handle)
{
	textDef_s *textDef = Item_GetTextDef(item);
	for (int i = 0; i < 4; ++i)
		if (!PC_Float_Parse(handle, &textDef->glowColor.v[i]))
			return 0;
	return 1;
}

// 00739CE0  ui/ui_shared_obj.cpp:3171 (140436ED0)
int ItemParse_shadowColor(itemDef_s *item, int handle)
{
	textDef_s *textDef = Item_GetTextDef(item);
	for (int i = 0; i < 4; ++i)
		if (!PC_Float_Parse(handle, &textDef->shadowColor.v[i]))
			return 0;
	return 1;
}

// 00739DD0  ui/ui_shared_obj.cpp:3184 (140436F90)
int ItemParse_fontBlur(itemDef_s *item, int handle)
{
	return PC_Float_Parse(handle, &Item_GetTextDef(item)->fontBlur) != 0;
}

// 00739E00  ui/ui_shared_obj.cpp:3194 (140437010)
int ItemParse_glowSize(itemDef_s *item, int handle)
{
	return PC_Float_Parse(handle, &Item_GetTextDef(item)->glowSize) != 0;
}

// 00739E30  ui/ui_shared_obj.cpp:3204 (140437090)
int ItemParse_shadowSize(itemDef_s *item, int handle)
{
	return PC_Float_Parse(handle, &Item_GetTextDef(item)->shadowSize) != 0;
}

// 00739E60  ui/ui_shared_obj.cpp:3215 (140437110)
int ItemParse_shadowOffset(itemDef_s *item, int handle)
{
	textDef_s *textDef = Item_GetTextDef(item);
	for (int i = 0; i < 2; ++i)
		if (!PC_Float_Parse(handle, &textDef->shadowOffset[i]))
			return 0;
	return 1;
}

// 00739F50  ui/ui_shared_obj.cpp:3228 (1404371D0)
int ItemParse_textstyle(itemDef_s *item, int handle)
{
	return PC_Int_Parse(handle, &Item_GetTextDef(item)->textStyle) != 0;
}

// 00739FA0  ui/ui_shared_obj.cpp:3249 (140437280)
int ItemParse_textfont(itemDef_s *item, int handle)
{
	return PC_Int_Parse(handle, &Item_GetTextDef(item)->fontEnum) != 0;
}

// 00739FD0  ui/ui_shared_obj.cpp:3260 (140437300)
int ItemParse_backcolor(itemDef_s *item, int handle)
{
	return PC_Color_Parse(handle, &item->window.backColor);
}

// 0073A0D0  ui/ui_shared_obj.cpp:3277 (1404373F0)
int ItemParse_forecolor(itemDef_s *item, int handle)
{
	for (int i = 0; i < 4; ++i)
	{
		if (!PC_Float_Parse(handle, &item->window.foreColor.v[i]))
			return 0;
		item->window.dynamicFlags[0] |= WINDOW_FORECOLOR_SET;
	}
	return 1;
}

// 0073A130  ui/ui_shared_obj.cpp:3298 (1404374F0)
int ItemParse_bordercolor(itemDef_s *item, int handle)
{
	return PC_Color_Parse(handle, &item->window.borderColor);
}

// 00736CB0  ui/ui_shared_obj.cpp:3314 (1404375E0)
int ItemParse_modal(itemDef_s *item, int)
{
	item->window.modal = 1;
	return 1;
}

// 0073A250  ui/ui_shared_obj.cpp:3327 (1404375F0)
int ItemParse_outlinecolor(itemDef_s *item, int handle)
{
	return PC_Color_Parse(handle, &item->window.outlineColor) != 0;
}

// 00739F80  ui/ui_shared_obj.cpp:3239 (140437250)
int ItemParse_rotation(itemDef_s *item, int handle)
{
	return PC_Float_Parse(handle, &item->window.rotation) != 0;
}

// 00736CC0  ui/ui_shared_obj.cpp:3337 (140437620)
int ItemParse_background(itemDef_s *item, int handle)
{
	return PC_Material_Parse(handle, item->imageTrack, &item->window.background);
}

// 00736EA0  ui/ui_shared_obj.cpp:3407 (1404378C0)
int ItemParse_onFocus(itemDef_s *item, int handle)
{
	return ParseEvent(handle, "onFocus", &item->onEvent);
}

// 00736EE0  ui/ui_shared_obj.cpp:3420 (140437920)
int ItemParse_leaveFocus(itemDef_s *item, int handle)
{
	return ParseEvent(handle, "leaveFocus", &item->onEvent);
}

// 00736FE0  ui/ui_shared_obj.cpp:3483 (140437C00)
int ItemParse_action(itemDef_s *item, int handle)
{
	return ParseEvent(handle, "action", &item->onEvent);
}

// 00737020  ui/ui_shared_obj.cpp:3496 (140437C60)
int ItemParse_accept(itemDef_s *item, int handle)
{
	return ParseEvent(handle, "onAccept", &item->onEvent);
}

// 007364D0  ui/ui_shared_obj.cpp:2275 (140434700)
int ItemParse_focusSound(itemDef_s *item, int handle)
{
	return ParseEvent(handle, "focusSound", &item->onEvent);
}

// 00736D60  ui/ui_shared_obj.cpp:3352 (140437700)
int ItemParse_doubleClick(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	if (!item->typeData.data || !Item_GetListBoxDef(item))
		return 0;
	return ParseEvent(handle, "doubleClick", &item->onEvent);
}

// 00736DD0  ui/ui_shared_obj.cpp:3373 (1404377A0)
int ItemParse_rightClick(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	if (!item->typeData.data || !Item_GetListBoxDef(item))
		return 0;
	return ParseEvent(handle, "RightClick", &item->onEvent);
}

// 00736E40  ui/ui_shared_obj.cpp:3394 (140437840)
int ItemParse_onEnter(itemDef_s *item, int handle)
{
	UIAnimInfo *animInfo = item->animInfo;
	return ParseEvent(handle, "onEnter", &animInfo->animStates[animInfo->animStateCount]->onEvent);
}

// 00736F20  ui/ui_shared_obj.cpp:3432 (140437980)
int ItemParse_mouseEnter(itemDef_s *item, int handle)
{
	return PC_Script_Parse(handle, &Item_GetFocusItemDef(item)->mouseEnter) != 0;
}

// 00736F50  ui/ui_shared_obj.cpp:3445 (140437A20)
int ItemParse_mouseExit(itemDef_s *item, int handle)
{
	return PC_Script_Parse(handle, &Item_GetFocusItemDef(item)->mouseExit) != 0;
}

// 00736F80  ui/ui_shared_obj.cpp:3458 (140437AC0)
int ItemParse_mouseEnterText(itemDef_s *item, int handle)
{
	return PC_Script_Parse(handle, &Item_GetFocusItemDef(item)->mouseEnterText) != 0;
}

// 00736FB0  ui/ui_shared_obj.cpp:3471 (140437B60)
int ItemParse_mouseExitText(itemDef_s *item, int handle)
{
	return PC_Script_Parse(handle, &Item_GetFocusItemDef(item)->mouseExitText) != 0;
}

// 00737060  ui/ui_shared_obj.cpp:3520 (140437CC0)
int ItemParse_dvarTest(itemDef_s *item, int handle)
{
	return PC_String_Parse(handle, &item->dvarTest);
}

// The plain dvar and profile keywords leave the range unspecified, unlike dvarFloat and profileFloat.
static int ParseItemVariable(itemDef_s *item, int handle, const char **name)
{
	Item_ValidateTypeData(item, handle);
	if (!PC_String_Parse(handle, name))
		return 0;
	if (item->typeData.data)
	{
		switch (item->dataType)
		{
		case 5: case 7: case 8: case 9: case 12: case 13: case 14: case 16: case 30:
			editFieldDef_s *editPtr = Item_GetEditFieldDef(item);
			editPtr->minVal = editPtr->maxVal = editPtr->defVal = -1.0f;
			break;
		}
	}
	return 1;
}

// 007370D0  ui/ui_shared_obj.cpp:3530 (140437D10)
int ItemParse_dvar(itemDef_s *item, int handle)
{
	return ParseItemVariable(item, handle, &item->dvar);
}

// 007371B0  ui/ui_shared_obj.cpp:3553 (140437E40)
int ItemParse_profile(itemDef_s *item, int handle)
{
	return ParseItemVariable(item, handle, &item->profileVar);
}

// 0073A370  ui/ui_shared_obj.cpp:3593 (140438070)
int ItemParse_maxChars(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	int maxChars;
	if (!item->typeData.data || !PC_Int_Parse(handle, &maxChars))
		return 0;
	editFieldDef_s *editPtr = Item_GetEditFieldDef(item);
	if (!editPtr)
		return 0;
	editPtr->maxChars = maxChars;
	return 1;
}

// 00737290  ui/ui_shared_obj.cpp:3614 (1404381A0)
int Item_Parse_maxCharsGotoNext(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	if (!item->typeData.data)
		return 0;
	editFieldDef_s *editPtr = Item_GetEditFieldDef(item);
	if (!editPtr)
		return 0;
	editPtr->maxCharsGotoNext = 1;
	return 1;
}

// 0073A3D0  ui/ui_shared_obj.cpp:3630 (140438240)
int ItemParse_maxPaintChars(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	int maxChars;
	if (!item->typeData.data || !PC_Int_Parse(handle, &maxChars))
		return 0;
	editFieldDef_s *editPtr = Item_GetEditFieldDef(item);
	if (!editPtr)
		return 0;
	editPtr->maxPaintChars = maxChars;
	return 1;
}

// 0073A430  ui/ui_shared_obj.cpp:3651 (140438370)
int ItemParse_dvarFloat(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	if (!item->typeData.data)
		return 0;
	editFieldDef_s *editPtr = Item_GetEditFieldDef(item);
	return editPtr && PC_String_Parse(handle, &item->dvar) && PC_Float_Parse(handle, &editPtr->defVal)
	    && PC_Float_Parse(handle, &editPtr->minVal) && PC_Float_Parse(handle, &editPtr->maxVal);
}

// 0073A2A0  ui/ui_shared_obj.cpp:3576 (140437F70)
int ItemParse_profileFloat(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	if (!item->typeData.data)
		return 0;
	editFieldDef_s *editPtr = Item_GetEditFieldDef(item);
	return editPtr && PC_String_Parse(handle, &item->profileVar) && PC_Float_Parse(handle, &editPtr->defVal)
	    && PC_Float_Parse(handle, &editPtr->minVal) && PC_Float_Parse(handle, &editPtr->maxVal);
}

// 00737690  ui/ui_shared_obj.cpp:3917 (1404389A0)
int ItemParse_actionOnEnterPressOnly(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	if (!item->typeData.data || (item->type != 22 && item->type != 10))
		return 0;
	// a list of choices: its actionOnEnterPressOnly
	*reinterpret_cast<int *>(reinterpret_cast<char *>(item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.data)
	                         + 0x284) = 1;
	return 1;
}

// 00737730  ui/ui_shared_obj.cpp:3957 (140438A00)
int ItemParse_enableDvar(itemDef_s *item, int handle)
{
	if (!PC_Script_Parse(handle, &item->enableDvar))
		return 0;
	item->dvarFlags |= 0x1;
	return 1;
}

// 00737770  ui/ui_shared_obj.cpp:3968 (140438A40)
int ItemParse_disableDvar(itemDef_s *item, int handle)
{
	if (!PC_Script_Parse(handle, &item->enableDvar))
		return 0;
	item->dvarFlags |= 0x2;
	return 1;
}

// 007377B0  ui/ui_shared_obj.cpp:3979 (140438A80)
int ItemParse_showDvar(itemDef_s *item, int handle)
{
	if (!PC_Script_Parse(handle, &item->enableDvar))
		return 0;
	item->dvarFlags |= 0x4;
	return 1;
}

// 007377F0  ui/ui_shared_obj.cpp:3990 (140438AC0)
int ItemParse_hideDvar(itemDef_s *item, int handle)
{
	if (!PC_Script_Parse(handle, &item->enableDvar))
		return 0;
	item->dvarFlags |= 0x8;
	return 1;
}

// 00737830  ui/ui_shared_obj.cpp:4001 (140438B00)
int ItemParse_focusDvar(itemDef_s *item, int handle)
{
	if (!PC_Script_Parse(handle, &item->enableDvar))
		return 0;
	item->dvarFlags |= 0x10;
	return 1;
}

// 00737870  ui/ui_shared_obj.cpp:4011 (140438B40)
int ItemParse_onEvent(itemDef_s *item, int handle)
{
	GenericEventHandler *event = static_cast<GenericEventHandler *>(Hunk_AllocAlign(sizeof(GenericEventHandler), 4));
	if (!PC_String_Parse(handle, &event->name))
		return 0;
	event->next = item->onEvent;
	item->onEvent = event;
	return PC_EventScript_Parse(handle, &event->eventScript) != 0;
}

// 00737910  ui/ui_shared_obj.cpp:4029 (140438BD0)
int ItemParse_execKey(itemDef_s *item, int handle)
{
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token))
		return 0;
	return ParseKey(handle, static_cast<unsigned char>(token.string[0]), &Item_GetFocusItemDef(item)->onKey);
}

// 0073A7E0  ui/ui_shared_obj.cpp:4054 (140438CC0)
int ItemParse_execKeyInt(itemDef_s *item, int handle)
{
	int key;
	if (!PC_Int_Parse(handle, &key))
		return 0;
	return ParseKey(handle, key, &Item_GetFocusItemDef(item)->onKey);
}

// 0073A850  ui/ui_shared_obj.cpp:4182 (140439520)
int ItemParse_gameMsgWindowIndex(itemDef_s *item, int handle)
{
	return PC_Int_Parse(handle, &item->typeData.textDef->textTypeData.gameMsgDef->gameMsgWindowIndex);
}

// 0073A8A0  ui/ui_shared_obj.cpp:4189 (140439540)
int ItemParse_gameMsgWindowMode(itemDef_s *item, int handle)
{
	return PC_Int_Parse(handle, &item->typeData.textDef->textTypeData.gameMsgDef->gameMsgWindowMode);
}

// 0073A8F0  ui/ui_shared_obj.cpp:4197 (140439560)
int ItemParse_selectBorder(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	return listPtr ? PC_Color_Parse(handle, &listPtr->selectBorder) : 0;
}

// 0073A930  ui/ui_shared_obj.cpp:4210 (1404395C0)
int ItemParse_elementHighlightColor(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	return listPtr ? PC_Color_Parse(handle, &listPtr->elementHighlightColor) : 0;
}

// 0073A970  ui/ui_shared_obj.cpp:4223 (140439620)
int ItemParse_elementBackgroundColor(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	return listPtr ? PC_Color_Parse(handle, &listPtr->elementBackgroundColor) : 0;
}

// 0073A9B0  ui/ui_shared_obj.cpp:4236 (140439680)
int ItemParse_disableColor(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	return listPtr ? PC_Color_Parse(handle, &listPtr->disableColor) : 0;
}

// 0073A9F0  ui/ui_shared_obj.cpp:4249 (1404396E0)
int ItemParse_focusColor(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	return listPtr ? PC_Color_Parse(handle, &listPtr->focusColor) : 0;
}

// 00737CD0  ui/ui_shared_obj.cpp:4262 (140439740)
int ItemParse_selectIcon(itemDef_s *item, int handle)
{
	pc_token_s token;
	if (!ValidListBox(item, handle) || !PC_ReadTokenHandle(handle, &token))
		return 0;
	String_Alloc(token.string);  // the Store never registers the icon
	return 1;
}

// 00737D70  ui/ui_shared_obj.cpp:4288 (1404397C0)
int ItemParse_backgroundItemListbox(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	return listPtr ? PC_Material_Parse(handle, item->imageTrack, &listPtr->backgroundItemListbox) : 0;
}

// 00737E30  ui/ui_shared_obj.cpp:4310 (1404398E0)
int ItemParse_highlightTexture(itemDef_s *item, int handle)
{
	listBoxDef_s *listPtr = ValidListBox(item, handle);
	return listPtr ? PC_Material_Parse(handle, item->imageTrack, &listPtr->highlightTexture) : 0;
}

// 00737EF0  ui/ui_shared_obj.cpp:4331 (140439A00)
int ItemParse_onListboxSelectionChange(itemDef_s *item, int handle)
{
	return ValidListBox(item, handle) ? ParseEvent(handle, "onListboxSelectionChange", &item->onEvent) : 0;
}

// 0073AA30  ui/ui_shared_obj.cpp:4349 (140439A90)
int ItemParse_ui3dWindowId(itemDef_s *item, int handle)
{
	return PC_Int_Parse(handle, &item->ui3dWindowId);
}

// botlib/l_precomp.h: a script file being read; only what is used here is named
struct token_s
{
	char string[1024];
	unsigned char unknown400[0x430 - 0x400];
	token_s *next;
};
struct source_s
{
	unsigned char unknown0[0x90];
	token_s *tokens;  // to read again before the file goes on
	unsigned char unknown98[0xB8 - 0x98];
	token_s token;    // the last one read
};
static_assert(offsetof(token_s, next) == 0x430 && offsetof(source_s, tokens) == 0x90 && offsetof(source_s, token) == 0xB8,
              "source_s");
enum { MAX_SOURCEFILES = 64 };
extern source_s *sourceFiles[MAX_SOURCEFILES];
token_s *PC_CopyToken(token_s *token);
int PC_ReadLineHandle(int handle, pc_token_s *token);  // the next token, 0 at the end of the line

// 004149E0  botlib/l_precomp.cpp:3164 (inlined, with PC_UnreadSourceToken)
static inline void PC_UnreadLastTokenHandle(int handle)
{
	if (handle < 1 || handle >= MAX_SOURCEFILES)
		return;
	source_s *source = sourceFiles[handle];
	if (!source)
		return;
	token_s *token = PC_CopyToken(&source->token);
	token->next = source->tokens;
	source->tokens = token;
}

struct ItemKeywordHashEntry  // KeywordHashEntry<itemDef_s, 1024, 378>
{
	const char *keyword;
	int (*func)(itemDef_s *item, int handle);
};
enum { ITEM_KEYWORD_HASH_SIZE = 1024, ITEM_KEYWORD_HASH_SEED = 378, MAX_MENUITEMS = 512, MAX_MULTI_CVARS = 32 };
extern ItemKeywordHashEntry *itemParseKeywordHash[ITEM_KEYWORD_HASH_SIZE];
extern animParamsDef_t *g_loadAnimStates[];  // g_load.animStates: an item's, while it is read

extern "C" int tolower(int c);
int Item_Parse(int handle, itemDef_s *item);
void Item_PropertiesToAnimState(itemDef_s *item, animParamsDef_t *animParams);

// Expression_Free, inline in the Store. The source line survives.
static inline void FreeItemExpression(ExpressionStatement &statement)
{
	if (statement.rpn)
		free(statement.rpn);
	if (statement.filename)
		free(statement.filename);
	statement.rpn = nullptr;
	statement.numRpn = 0;
	statement.filename = nullptr;
}

// 00733D10  ui/ui_shared_obj.cpp:136 (140430B30)
void Menu_FreeItemMemory(itemDef_s *item)
{
	FreeItemExpression(item->visibleExp);
	// B1422: the original checks both views of the union without inspecting dataType.
	if (item->typeData.imageDef)
		FreeItemExpression(item->typeData.imageDef->materialExp);
	if (item->typeData.textDef && item->typeData.textDef->textExpData)
		FreeItemExpression(item->typeData.textDef->textExpData->textExp);
	if (item->rectExpData)
	{
		FreeItemExpression(item->rectExpData->rectXExp);
		FreeItemExpression(item->rectExpData->rectYExp);
		FreeItemExpression(item->rectExpData->rectWExp);
		FreeItemExpression(item->rectExpData->rectHExp);
	}
}

// 00734360  ui/ui_shared_obj.cpp:370 (140430FD0)
int PC_Int_ParseLine(int handle, int *i)
{
	pc_token_s token;
	if (!PC_ReadLineHandle(handle, &token))
		return 0;
	bool negative = false;
	if (token.string[0] == '-')
	{
		if (!PC_ReadLineHandle(handle, &token))
			return 0;
		negative = true;
	}
	if (token.type != PC_NUMBER)
	{
		PC_ERROR(handle, "expected integer but found %s\n", token.string);
		return 0;
	}
	*i = negative ? -token.intvalue : token.intvalue;
	return 1;
}

// 00734400  ui/ui_shared_obj.cpp:463 (1404312F0): a number, or nothing is read
int PC_Flag_ParseOptional(int handle, int *flag)
{
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token))
		return 0;
	if (token.type == PC_NUMBER)
	{
		*flag = token.intvalue;
		return 1;
	}
	PC_UnreadLastTokenHandle(handle);
	return 0;
}

// 00738490  ui/ui_shared_obj.cpp:549 (140431570): x y w h, then optional: the alignments, and which point x and y are of
int PC_Rect_Parse(int handle, rectDef_s *r)
{
	if (!PC_Float_Parse(handle, &r->x) || !PC_Float_Parse(handle, &r->y) || !PC_Float_Parse(handle, &r->w) ||
	    !PC_Float_Parse(handle, &r->h))
		return 0;
	if (!PC_Flag_ParseOptional(handle, &r->horzAlign))
		r->horzAlign = 0;
	if (!PC_Flag_ParseOptional(handle, &r->vertAlign))
		r->vertAlign = 0;
	int refPoint;
	if (PC_Flag_ParseOptional(handle, &refPoint) && refPoint)
	{
		if (refPoint == 1)
			r->x = r->x - r->w * 0.5f;
		else if (refPoint == 2)
			r->x = r->x - r->w;
		else
			PC_ERROR(handle, "invalid horizontal reference point\n");
	}
	if (PC_Flag_ParseOptional(handle, &refPoint) && refPoint)
	{
		if (refPoint == 1)
			r->y = r->y - r->h * 0.5f;
		else if (refPoint == 2)
			r->y = r->y - r->h;
		else
			PC_ERROR(handle, "invalid vertical reference point\n");
	}
	return 1;
}

// 007346A0  ui/ui_shared_obj.cpp:635 (140431790): what stands between { and }, with one space after each token
int PC_Script_Parse(int handle, const char **out)
{
	enum { PC_STRING = 1, PC_LITERAL = 2, PC_PUNCTUATION = 5, PC_SKIPPED = 6, P_REF = 0x1E };  // some names made up
	char script[0x1400];
	pc_token_s token;
	memset(script, 0, sizeof(script));
	if (!PC_ReadTokenHandle(handle, &token) || I_stricmp(token.string, "{"))
		return 0;
	while (PC_ReadTokenHandle(handle, &token))
	{
		if (!I_stricmp(token.string, "}"))
		{
			*out = String_Alloc(script);
			return 1;
		}
		if (strlen(script) + strlen(token.string) > sizeof(script))
			return 0;
		if (token.type == PC_STRING || token.type == PC_LITERAL)
			I_strncat(script, sizeof(script), va("\"%s\" ", token.string));
		else if (token.type != PC_SKIPPED)
		{
			I_strncat(script, sizeof(script), token.string);
			if (token.type != PC_PUNCTUATION || token.subtype != P_REF)
				I_strncat(script, sizeof(script), " ");
		}
		if (strlen(script) + 1 > sizeof(script))  // never: I_strncat cuts
			return 0;
	}
	return 0;
}

// 007385F0  ui/ui_shared_obj.cpp:1307 (140432A00): the sizes, then the sides that are drawn, or all
int WindowParse_frame(windowDef_t *window, int handle)
{
	window->frameTexSize = 0.5f;
	window->frameSize = 0.0f;
	if (!PC_Float_Parse(handle, &window->frameSize) || !PC_Float_Parse(handle, &window->frameTexSize))
		return 0;
	pc_token_s token;
	while (PC_ReadTokenHandle(handle, &token))
	{
		if (token.type != PC_NUMBER)
		{
			PC_UnreadLastTokenHandle(handle);
			break;
		}
		if ((unsigned int)token.intvalue > 0xFF)
		{
			PC_ERROR(handle, "frame side value our of range '%d'\n", token.intvalue);
			return 0;
		}
		window->frameSides |= token.intvalue;
	}
	if (!window->frameSides)
		window->frameSides = 0xFF;
	return 1;
}

// 0073AC00  ui/ui_shared_obj.cpp:1233 (140432880): a keyword that isn't known is only reported
int Item_Parse(int handle, itemDef_s *item)
{
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token) || token.string[0] != '{')
		return 0;
	while (true)
	{
		if (!PC_ReadTokenHandle(handle, &token))
		{
			PC_ERROR(handle, "end of file inside menu item\n");
			return 0;
		}
		if (token.string[0] == '}')
			return 1;
		if (token.string[0] == ';')
			continue;
		int hash = 0;
		for (int i = 0; token.string[i]; ++i)
			hash += tolower(token.string[i]) * (i + ITEM_KEYWORD_HASH_SEED);
		const ItemKeywordHashEntry *key =
		    itemParseKeywordHash[(hash + (hash >> 8)) & (ITEM_KEYWORD_HASH_SIZE - 1)];
		if (!key || I_stricmp(key->keyword, token.string))
		{
			PC_ERROR(handle, "unknown menu item keyword %s", token.string);
			continue;
		}
		if (!key->func(item, handle))
		{
			PC_ERROR(handle, "couldn't parse menu item keyword %s", token.string);
			return 0;
		}
	}
}

static inline void *UI_Alloc(int size) { return Hunk_AllocAlign(size, 4); }

// 00735DF0  ui/ui_shared_obj.cpp:1788 (140433870): makes the data for an item's type, once
void Item_ValidateTypeData(itemDef_s *item, int handle)
{
	const float DEFAULT_TEXT_SCALE = 0.55f;
	const int type = item->type;
	if (item->typeData.data)
	{
		if (item->dataType != type)
			PC_ERROR(handle,
			         "Attempting to change type from %d to %d.\nMove the type definition higher up in the itemDef.\n",
			         item->dataType, type);
		return;
	}
	item->dataType = type;
	int focusDataSize = 0;
	switch (type)
	{
	case 5: case 7: case 8: case 9: case 12: case 13: case 14: case 16: case 30:
		focusDataSize = sizeof(editFieldDef_s);
		break;
	case 11:
		focusDataSize = sizeof(enumDvarDef_s);
		break;
	case 10: case 22:
		focusDataSize = sizeof(multiDef_s);
		break;
	case ITEM_TYPE_LISTBOX:
		focusDataSize = sizeof(listBoxDef_s);
		break;
	case 2: case 6:
		item->typeData.data = UI_Alloc(0x18);  // imageDef_s, ownerDrawDef_s
		memset(item->typeData.data, 0, 0x18);
		return;
	case 1: case 18:
		item->typeData.data = UI_Alloc(sizeof(textDef_s));
		item->typeData.textDef->textscale = DEFAULT_TEXT_SCALE;
		return;
	case 3: case 20:
		item->typeData.data = UI_Alloc(sizeof(textDef_s));
		item->typeData.textDef->textTypeData.data = UI_Alloc(sizeof(focusItemDef_s));
		item->typeData.textDef->textscale = DEFAULT_TEXT_SCALE;
		return;
	case 19: case ITEM_TYPE_BLANK_BUTTON:
		item->typeData.data = UI_Alloc(sizeof(focusItemDef_s));
		return;
	case 15:
		item->typeData.data = UI_Alloc(sizeof(textDef_s));
		item->typeData.textDef->textTypeData.data = UI_Alloc(sizeof(gameMsgDef_s));
		item->typeData.textDef->textscale = DEFAULT_TEXT_SCALE;
		return;
	default:
		return;
	}
	item->typeData.data = UI_Alloc(sizeof(textDef_s));
	item->typeData.textDef->textTypeData.data = UI_Alloc(sizeof(focusItemDef_s));
	item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.data = UI_Alloc(focusDataSize);
	item->typeData.textDef->textscale = DEFAULT_TEXT_SCALE;
	if (type == 5 || type == 7 || type == 13 || type == 14 || type == 30)
	{
		editFieldDef_s *editPtr = Item_GetEditFieldDef(item);
		if (!editPtr->maxPaintChars)
			editPtr->maxPaintChars = 256;
	}
}

// 0073AD90  ui/ui_shared_obj.cpp:1878 (140433BF0)
int MenuParse_itemDef(menuDef_t *menu, int handle)
{
	if (menu->itemCount >= MAX_MENUITEMS)
	{
		Com_Error(ERR_DROP, "\x15too many itemDefs for menu '%s'. MAX is %i \n", menu->window.name, MAX_MENUITEMS);
		return 1;
	}
	itemDef_s *item = static_cast<itemDef_s *>(UI_Alloc(sizeof(itemDef_s)));
	memset(item, 0, sizeof(*item));  // Item_Init (007353A0), inlined
	item->imageTrack = menu->imageTrack;
	item->ui3dWindowId = -1;
	item->hideBits = ~0ull;
	item->window.borderSize = 1.0f;
	for (float &c : item->window.foreColor.v)
		c = 1.0f;
	Item_ValidateTypeData(item, handle);
	if (!Item_Parse(handle, item))
	{
		Menu_FreeItemMemory(item);
		return 0;
	}
	if (item->animInfo)  // Item_PostParse (00735430), inlined
	{
		const int size = item->animInfo->animStateCount * (int)sizeof(animParamsDef_t *);
		item->animInfo->animStates = static_cast<animParamsDef_t **>(UI_Alloc(size));
		memcpy(item->animInfo->animStates, g_loadAnimStates, size);
	}
	if (item->type == ITEM_TYPE_LISTBOX)
	{
		listBoxDef_s *listPtr = Item_GetListBoxDef(item);
		listPtr->cursorPos[0] = 0;
		listPtr->startPos[0] = 0;
		listPtr->endPos[0] = 0;
	}
	item->parent = menu;
	menu->items[menu->itemCount++] = item;
	return 1;
}

// 1404336E0, not in the server
int ItemParse_ownerdrawFlag(itemDef_s *item, int handle)
{
	int flag;
	if (!PC_Int_Parse(handle, &flag))
		return 0;
	item->window.ownerDrawFlags |= flag;
	return 1;
}

// 00738E30  ui/ui_shared_obj.cpp:2532 (140434F00): the first column's for all, then one for each of the others
int ItemParse_elementtype(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	if (!item->typeData.data)
		return 0;
	listBoxDef_s *listPtr = Item_GetListBoxDef(item);
	if (!listPtr)
		return 0;
	PC_Int_Parse(handle, &listPtr->columnInfo[0].elementStyle);
	for (int i = 1; i < 16; ++i)
		listPtr->columnInfo[i].elementStyle = listPtr->columnInfo[0].elementStyle;
	for (int i = 1; i < listPtr->numColumns; ++i)
	{
		listPtr->columnInfo[i].elementStyle = 0;
		PC_Int_Parse(handle, &listPtr->columnInfo[i].elementStyle);
	}
	return 1;
}

// 00738ED0  ui/ui_shared_obj.cpp:2562 (140435050): how many, then a position, a width, how many characters and
// optionally an alignment for each
int ItemParse_columns(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	if (!item->typeData.data)
		return 0;
	listBoxDef_s *listPtr = Item_GetListBoxDef(item);
	int num;
	if (!listPtr || !PC_Int_Parse(handle, &num))
		return 0;
	if (num > 16)
		num = 16;
	listPtr->numColumns = num;
	for (int i = 0; i < num; ++i)
	{
		int pos;
		int width;
		int maxChars;
		int align;
		if (!PC_Int_Parse(handle, &pos) || !PC_Int_Parse(handle, &width) || !PC_Int_Parse(handle, &maxChars))
			return 0;
		listPtr->columnInfo[i].rect.x = (float)pos;
		listPtr->columnInfo[i].rect.w = (float)width;
		listPtr->columnInfo[i].rect.h = listPtr->elementHeight;
		listPtr->columnInfo[i].maxChars = maxChars;
		listPtr->columnInfo[i].rect.horzAlign = PC_Int_ParseLine(handle, &align) ? align : 0;
	}
	return 1;
}

// 007395F0  ui/ui_shared_obj.cpp:2768 (140435CC0): how many rows and columns, and each column's rectangle, characters,
// alignments and type
int ItemParse_menuarea(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	if (!item->typeData.data)
		return 0;
	listBoxDef_s *listPtr = Item_GetListBoxDef(item);
	if (!listPtr)
		return 0;
	if (!PC_Int_Parse(handle, &listPtr->maxRows) || !PC_Int_Parse(handle, &listPtr->numColumns))
		return 1;
	listPtr->rowCount = 0;
	listPtr->rows = static_cast<MenuRow *>(UI_Alloc(listPtr->maxRows * (int)sizeof(MenuRow)));
	for (int i = 0; i < listPtr->maxRows; ++i)
		listPtr->rows[i].cells = static_cast<MenuCell *>(UI_Alloc(listPtr->numColumns * (int)sizeof(MenuCell)));
	for (int i = 0; i < listPtr->numColumns; ++i)
	{
		columnInfo_s *column = &listPtr->columnInfo[i];
		int type;
		if (!PC_Float_Parse(handle, &column->rect.x) || !PC_Float_Parse(handle, &column->rect.y) ||
		    !PC_Float_Parse(handle, &column->rect.w) || !PC_Float_Parse(handle, &column->rect.h) ||
		    !PC_Int_Parse(handle, &column->maxChars) || !PC_Int_ParseLine(handle, &column->rect.horzAlign) ||
		    !PC_Int_ParseLine(handle, &column->rect.vertAlign) || !PC_Int_ParseLine(handle, &type))
			return 0;
		for (int j = 0; j < listPtr->maxRows; ++j)
		{
			listPtr->rows[j].cells[i].maxChars = column->maxChars;
			listPtr->rows[j].cells[i].stringValue = static_cast<char *>(UI_Alloc(column->maxChars));
			listPtr->rows[j].cells[i].type = type;
		}
	}
	return 1;
}

// { "Text"; "value"; .. } into a multi's lists
static inline int ParseStrList(int handle, multiDef_s *multiPtr)
{
	pc_token_s token;
	multiPtr->count = 0;
	multiPtr->actionOnEnterPressOnly = 0;
	multiPtr->strDef = 1;
	if (!PC_ReadTokenHandle(handle, &token) || token.string[0] != '{')
		return 0;
	bool second = false;
	while (PC_ReadTokenHandle(handle, &token))
	{
		if (token.string[0] == '}')
			return 1;
		if (token.string[0] == ',' || token.string[0] == ';')
			continue;
		if (!second)
		{
			multiPtr->dvarList[multiPtr->count] = String_Alloc(token.string);
			second = true;
			continue;
		}
		multiPtr->dvarStr[multiPtr->count] = String_Alloc(token.string);
		second = false;
		if (++multiPtr->count >= MAX_MULTI_CVARS)
			return 0;
	}
	PC_ERROR(handle, "end of file inside menu item\n");
	return 0;
}
static inline int ParseFloatList(int handle, multiDef_s *multiPtr)
{
	pc_token_s token;
	multiPtr->count = 0;
	multiPtr->actionOnEnterPressOnly = 0;
	multiPtr->strDef = 0;
	if (!PC_ReadTokenHandle(handle, &token) || token.string[0] != '{')
		return 0;
	while (PC_ReadTokenHandle(handle, &token))
	{
		if (token.string[0] == '}')
			return 1;
		if (token.string[0] == ',' || token.string[0] == ';')
			continue;
		multiPtr->dvarList[multiPtr->count] = String_Alloc(token.string);
		if (!PC_Float_Parse(handle, &multiPtr->dvarValue[multiPtr->count]) || ++multiPtr->count >= MAX_MULTI_CVARS)
			return 0;
	}
	PC_ERROR(handle, "end of file inside menu item\n");
	return 0;
}
static inline multiDef_s *MultiOfType(itemDef_s *item, int handle, int type)
{
	Item_ValidateTypeData(item, handle);
	if (!item->typeData.data || item->type != type)
		return nullptr;
	return item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;
}

// 007372D0  ui/ui_shared_obj.cpp:3669 (140438470)
int ItemParse_dvarStrList(itemDef_s *item, int handle)
{
	multiDef_s *multiPtr = MultiOfType(item, handle, 10);
	return multiPtr ? ParseStrList(handle, multiPtr) : 0;
}

// 00737460  ui/ui_shared_obj.cpp:3731 (140438590)
int ItemParse_profileStrList(itemDef_s *item, int handle)
{
	multiDef_s *profileMultiPtr = MultiOfType(item, handle, 22);
	return profileMultiPtr ? ParseStrList(handle, profileMultiPtr) : 0;
}

// 0073A500  ui/ui_shared_obj.cpp:3793 (1404386B0)
int ItemParse_dvarFloatList(itemDef_s *item, int handle)
{
	multiDef_s *multiPtr = MultiOfType(item, handle, 10);
	return multiPtr ? ParseFloatList(handle, multiPtr) : 0;
}

// 0073A670  ui/ui_shared_obj.cpp:3847 (1404387D0)
int ItemParse_profileFloatList(itemDef_s *item, int handle)
{
	multiDef_s *profileMultiPtr = MultiOfType(item, handle, 22);
	return profileMultiPtr ? ParseFloatList(handle, profileMultiPtr) : 0;
}

// 007375F0  ui/ui_shared_obj.cpp:3900 (1404388F0)
int ItemParse_dvarEnumList(itemDef_s *item, int handle)
{
	Item_ValidateTypeData(item, handle);
	enumDvarDef_s *enumDvarPtr =
	    item->dataType == 11 ? item->typeData.textDef->textTypeData.focusItemDef->focusTypeData.enumDvar : nullptr;
	if (item->type != 11)
		return 0;
	if (enumDvarPtr->enumDvarName)
	{
		PC_ERROR(handle, "enumDvarList already given");
		return 0;
	}
	pc_token_s token;
	if (!PC_ReadTokenHandle(handle, &token))
		return 0;
	enumDvarPtr->enumDvarName = String_Alloc(token.string);
	return 1;
}

// 0073C390  ui/ui_utils.cpp:609 (inlined)
static inline void Item_AnimStateToProperties(const animParamsDef_t *animParams, itemDef_s *item)
{
	item->window.name = animParams->name;
	item->window.rectClient = animParams->rectClient;
	item->window.borderSize = animParams->borderSize;
	item->window.rotation = animParams->rotation;
	item->window.foreColor = animParams->foreColor;
	item->window.backColor = animParams->backColor;
	item->window.borderColor = animParams->borderColor;
	item->window.outlineColor = animParams->outlineColor;
	if (textDef_s *textDef = Item_GetTextDef(item))
		textDef->textscale = animParams->textScale;
}

// 0073AF60  ui/ui_shared_obj.cpp:4354 (140439AA0): a state holds what its keywords make of the item, which then gets
// its own look back
int ItemParse_state(itemDef_s *item, int handle)
{
	if (!item->animInfo)
	{
		item->animInfo = static_cast<UIAnimInfo *>(UI_Alloc(sizeof(UIAnimInfo)));
		item->animInfo->animStates = g_loadAnimStates;
		item->animInfo->animStates[0] = static_cast<animParamsDef_t *>(UI_Alloc(sizeof(animParamsDef_t)));
		Item_PropertiesToAnimState(item, item->animInfo->animStates[0]);
		item->animInfo->animStates[0]->name = String_Alloc("Default");
		++item->animInfo->animStateCount;
	}
	item->animInfo->animStates[item->animInfo->animStateCount] =
	    static_cast<animParamsDef_t *>(UI_Alloc(sizeof(animParamsDef_t)));
	Item_PropertiesToAnimState(item, item->animInfo->animStates[item->animInfo->animStateCount]);
	const int result = Item_Parse(handle, item);
	if (!result)
		PC_ERROR(handle, "Error parsing state!");
	const animParamsDef_t tempState = *item->animInfo->animStates[item->animInfo->animStateCount];
	Item_PropertiesToAnimState(item, item->animInfo->animStates[item->animInfo->animStateCount]);
	Item_AnimStateToProperties(&tempState, item);
	++item->animInfo->animStateCount;
	return result;
}

extern "C" int __stdio_common_vsprintf(unsigned long long options, char *buffer, size_t count, const char *format,
                                       void *locale, __builtin_va_list args);
extern "C" unsigned long long *__local_stdio_printf_options();

extern char s_sourceErrorText[4096];  // name made up: a static of the function below

// 007340F0  ui/ui_shared_obj.cpp:244 (140430CD0): the Store no longer reports it
void PC_SourceError(int, char *format, ...)
{
	__builtin_va_list args;
	__builtin_va_start(args, format);
	__stdio_common_vsprintf(*__local_stdio_printf_options() | 1, s_sourceErrorText, sizeof(s_sourceErrorText), format,
	                        nullptr, args);
	__builtin_va_end(args);
}
#endif
