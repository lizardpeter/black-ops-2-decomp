// ui/ui_shared_obj.cpp, Store build: the .menu parser's handler for each keyword. The keyword tables name them: 1409018A0
// for menuDef, 140901BC0 for itemDef, rows of {keyword, handler}. Each comment gives the server's address and the Store
// MP's. Where the Store folded two identical handlers into one, only the first is here.
#define T6_SOURCE "ui/ui_shared_obj.cpp"
#ifdef T6_STORE
#include "gfx_d3d/r_store_local.h"
#include "universal/q_shared.h"
#include "ui/ui_shared.h"

#define PC_ERROR(handle, ...) PC_SourceError(handle, const_cast<char *>(__VA_ARGS__))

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

#endif
