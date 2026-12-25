// ui: the menu system (ui_main.cpp, ui_shared.cpp) and the screen placement it draws with.
#pragma once

#include "qcommon/qcommon.h"

#define MAX_UI_CONTEXTS 1  // a macro: the bounds asserts' text shows it expanded

struct Font_s;
struct Material;
union vec4_t;

// The 640x480 virtual screen's mapping to the window (0x7C bytes, no pointers: the same in every build).
struct ScreenPlacement
{
	float scaleVirtualToReal[2];
	float scaleVirtualToFull[2];
	float scaleRealToVirtual[2];
	float virtualViewableMin[2];
	float virtualViewableMax[2];
	float virtualTweakableMin[2];
	float virtualTweakableMax[2];
	float realViewportBase[2];
	float realViewportSize[2];
	float realViewportMid[2];
	float realViewableMin[2];
	float realViewableMax[2];
	float realTweakableMin[2];
	float realTweakableMax[2];
	float subScreen[2];
	float hudSplitscreenScale;
};
static_assert(sizeof(ScreenPlacement) == 0x7C, "ScreenPlacement");

extern ScreenPlacement scrPlaceFull;                  // client/screen_placement.cpp
extern ScreenPlacement scrPlaceView[MAX_UI_CONTEXTS];  // client/screen_placement.cpp

const ScreenPlacement *ScrPlace_GetView(LocalClientNum_t localClientNum);
float ScrPlace_RealFromVirtual_Width(const ScreenPlacement *scrPlace, float width);
float ScrPlace_VirtualFromReal_Width(const ScreenPlacement *scrPlace, float width);
float ScrPlace_VirtualFromReal_Height(const ScreenPlacement *scrPlace, float height);
void ScrPlace_HiResApplyRect(float *x, float *y, float *w, float *h);
void ScrPlace_ApplyRect(const ScreenPlacement *scrPlace, float *x, float *y, float *w, float *h, int horzAlign,
                        int vertAlign);
extern float cg_hudSplitscreenScale;  // client/screen_placement.cpp

float ScrPlace_HiResGetScaleX();
float ScrPlace_ApplyX(const ScreenPlacement *scrPlace, float x, int horzAlign);
float ScrPlace_ApplyY(const ScreenPlacement *scrPlace, float y, int vertAlign);
extern ScreenPlacement scrPlaceFullUnsafe;  // client/screen_placement.cpp
float ScrPlace_HiResGetScaleY();
float ScrPlace_RealFromVirtual_Height(const ScreenPlacement *scrPlace, float height);

#ifdef T6_STORE
// The Store build's high-resolution screenshot state (CL_TakeHiResShot): while a shot is taken the screen is drawn
// scaled by scale[]. Unnamed in every build with symbols (the servers return 1 from ScrPlace_HiResGetScale*); the
// fields are what the Store's ScrPlace functions read (ScrPlace_ApplyRect 1401F65E0).
struct HiResShot
{
	int active;
	float scale[2];
	float offset[2];  // the tile being drawn, in screens (ScrPlace_HiResApplyRect)
	// Demo_HiResScreenshotInternal 1405DF940 writes scale[] and offset[] a second time here (the Xbox 360's
	// R_BeginHiResShot and R_UpdateHiResShot keep a renderer-side copy) and clears the qword at +0x28
	float unknown14[2];
	float unknown1C[2];
	int unknown24;
	unsigned long long unknown28;
};
static_assert(sizeof(HiResShot) == 0x30, "HiResShot");
extern HiResShot s_hiResShot;  // client/screen_placement.cpp
#endif

// The menus' shared materials and fonts (CachedAssets_t). The Store build has no vertical scroll bar arrows: its
// UI_AssetCache registers its first material, "ui_scrollbar_arrow_left", at offset 0 and its fonts start at 0x68.
struct CachedAssets_t
{
#ifndef T6_STORE
	Material *scrollBarArrowUp;
	Material *scrollBarArrowDown;
#endif
	Material *scrollBarArrowLeft;
	Material *scrollBarArrowRight;
	Material *scrollBar;
	Material *scrollBarThumb;
	Material *sliderBar;
	Material *sliderThumb;
	Material *whiteMaterial;
	Material *cursor;
	Material *dvarlistArrowLeft;
	Material *dvarlistArrowRight;
	Material *line;
	Material *blur;
	Material *lineGraph;
	Font_s *bigFont;
	Font_s *smallFont;
	Font_s *consoleFont;
	Font_s *boldFont;
	Font_s *textFont;
	Font_s *extraBigFont;
	Font_s *extraSmallFont;
	Font_s *fxFont;
	void *itemFocusSound;
};
#if __SIZEOF_POINTER__ == 8 && defined(T6_STORE)
static_assert(__builtin_offsetof(CachedAssets_t, bigFont) == 0x68, "CachedAssets_t (Store)");
#elif __SIZEOF_POINTER__ == 4
static_assert(sizeof(CachedAssets_t) == 0x60, "CachedAssets_t");
#endif

// The menus' shared state; only what reconstructed code uses so far.
struct gameTypeInfo
{
	char gameType[12];
	char gameTypeName[32];
	char gameTypeShortName[32];
	char gameTypeNameCaps[32];
	int splitscreen;
};
#ifdef T6_STORE
struct mapInfo  // the server's is 0x70 bytes; only what is used here is named
{
	char mapName[32];
	char mapLoadName[24];
	unsigned char unknown38[0x140 - 0x38];
};
#endif
struct sharedUiInfo_t
{
	CachedAssets_t assets;
#ifdef T6_STORE
	unsigned char unknownB0[0x57C - 0xB0];
	int numGameTypes;
	gameTypeInfo gameTypes[32];
	unsigned char unknown1380[0x3184 - 0x1380];
	int numCustomMatchGameTypes;
	gameTypeInfo customMatchGameTypes[32];
	unsigned char unknown3F88[0xB48C - 0x3F88];
	int numJoinGameTypes;
	gameTypeInfo joinGameTypes[32];
	int mapCount;
	int mapsLoadedCount;
	mapInfo mapList[128];
	unsigned char unknown16298[0x2F730 - 0x16298];
	unsigned long long visibilityBits[1];  // by LocalClientNum_t
	unsigned long long localVisibilityBits[1];  // by LocalClientNum_t
#endif
};
#ifdef T6_STORE
// 1421296F4, 1421296F8 (UI_ValidatePrivateMatchGametype_f 1404201E0) and 142155CA8 (Script_SetUIVisibilityBit 14041E4F0)
static_assert(__builtin_offsetof(sharedUiInfo_t, numCustomMatchGameTypes) == 0x3184, "sharedUiInfo_t (Store)");
static_assert(__builtin_offsetof(sharedUiInfo_t, mapCount) == 0xC290, "sharedUiInfo_t (Store: UI_GetMapLocationName 1404083A0)");
static_assert(__builtin_offsetof(sharedUiInfo_t, localVisibilityBits) == 0x2F738, "sharedUiInfo_t (Store)");
#endif
extern sharedUiInfo_t sharedUiInfo;  // ui/ui_main.cpp

enum
{
	UI_FONT_DEFAULT = 0,
	UI_FONT_NORMAL = 1,
	UI_FONT_BIG = 2,
	UI_FONT_SMALL = 3,
	UI_FONT_BOLD = 4,
	UI_FONT_CONSOLE = 5,
	UI_FONT_EXTRABIG = 6,
	UI_FONT_EXTRASMALL = 7,
	UI_FONT_FX = 8,
};

Font_s *UI_GetFontHandleDefault(float scale);
Font_s *UI_GetFontHandle(const ScreenPlacement *scrPlace, int fontEnum, float scale);
int UI_TextWidth(LocalClientNum_t localClientNum, const char *text, int maxChars, Font_s *font, float scale);
void UI_DrawTextPadding(LocalClientNum_t localClientNum, const ScreenPlacement *scrPlace, const char *text,
                        int maxChars, Font_s *font, float x, float y, int horzAlign, int vertAlign, float scale,
                        const vec4_t &color, int style, float padding);
void UI_DrawText(const ScreenPlacement *scrPlace, const char *text, int maxChars, Font_s *font, float x, float y,
                 int horzAlign, int vertAlign, float scale, const vec4_t &color, int style,
                 LocalClientNum_t localClientNum);
const char *UI_SafeTranslateString(const char *reference);
// ui_atoms.cpp
void UI_DrawHandlePic(const ScreenPlacement *scrPlace, float x, float y, float w, float h, int horzAlign,
                      int vertAlign, const vec4_t &color, Material *material);

#ifdef T6_STORE
struct menuDef_t;
struct BlurStackEntry
{
	char menuName[64];
};
struct UiMenuMap_t
{
	unsigned int hash;
	menuDef_t *menu;
};
struct menuClientNum_t
{
	menuDef_t *menu;
	LocalClientNum_t localClientNum;
};
// ui/ui_localvars.h
enum UILocalVarType : int
{
	UILOCALVAR_INT = 0,
	UILOCALVAR_FLOAT = 1,
	UILOCALVAR_STRING = 2,
};
struct UILocalVar
{
	UILocalVarType type;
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
static_assert(sizeof(UILocalVarContext) == 0x1800, "UILocalVarContext");
#endif

// One UI context (0x21B4 bytes on the server); only the fields reconstructed code uses. Pointers in the menu table
// before menuCount make the x64 offsets larger (tools/pdb/layout64.py; the Store's IN_MouseMove agrees).
struct UiContext
{
	UIContextIndex_t contextIndex;
	float bias;
	int realTime;
	int frameTime;
	struct
	{
		float x;
		float y;
	} cursor;  // in the 640x480 virtual screen
	int isCursorVisible;
#ifdef T6_STORE
	unsigned char unknown1C[0x30 - 0x1C];
	BlurStackEntry blurMenuStack[8];
	int blurMenuStackIndex;  // the last one, -1 for none
	UiMenuMap_t Menus[600];  // by hash
#else
	unsigned char unknown1C[0x14F4 - 0x1C];
#endif
	int menuCount;
#ifdef T6_STORE
	menuClientNum_t menuStack[16];
	int openMenuCount;
	bool enableSlideAndFadeEffectForMenu;
	UILocalVarContext localVars;
	menuDef_t *uiBlurMenu;
	menuDef_t *menuToastPopupMenu;
	menuDef_t *subtitlesMenu;
	menuDef_t *cinematicSubtitlesMenu;
	UiMenuMap_t history[4];  // the last ones found by name
	unsigned char historyPos;
	unsigned char historyCount;
#else
	unsigned char unknown14F8[0x21B4 - 0x14F8];
#endif
};

enum uiMenuCommand_t
{
	UIMENU_NONE = 0,
	UIMENU_SCRIPT_POPUP = 7,  // a script's popup menu (UI_ClosePopupScriptMenu closes only these)
	UIMENU_INGAME = 8,  // the in-game menu: keys go to the game (UI_KeysBypassMenu)
};

// The UI's state for one context (0x24E8 bytes on the server); only the fields reconstructed code uses.
struct uiInfo_s
{
	UiContext uiDC;
	int playerRefresh;
	int playerIndex;
	int timeIndex;
	int previousTimes[4];
	uiMenuCommand_t currentMenuType;
#ifdef T6_STORE
	bool allowScriptMenuResponse;
	unsigned char unknown4151[0x4468 - 0x4151];
#else
	unsigned char unknown21D4[0x24E8 - 0x21D4];
#endif
};
#ifdef T6_STORE
static_assert(sizeof(UiContext) == 0x4130 && __builtin_offsetof(UiContext, blurMenuStackIndex) == 0x230 &&
                  __builtin_offsetof(UiContext, openMenuCount) == 0x28C0 && __builtin_offsetof(UiContext, localVars) == 0x28C8 &&
                  __builtin_offsetof(UiContext, uiBlurMenu) == 0x40C8 && __builtin_offsetof(UiContext, historyCount) == 0x4129,
              "UiContext (Store)");
static_assert(__builtin_offsetof(uiInfo_s, uiDC.menuCount) == 0x27B8, "UiContext.menuCount (Store: IN_MouseMove 140499A10)");
static_assert(__builtin_offsetof(uiInfo_s, currentMenuType) == 0x414C, "uiInfo_s.currentMenuType (Store: IN_MouseMove 140499A10)");
// CG_DeployServerCommand 140155C50's inlined UI_ClosePopupScriptMenu sets it around UI_CloseFocusedMenu
static_assert(__builtin_offsetof(uiInfo_s, allowScriptMenuResponse) == 0x4150, "uiInfo_s.allowScriptMenuResponse");
#else
static_assert(sizeof(UiContext) == 0x21B4, "UiContext");
static_assert(sizeof(uiInfo_s) == 0x24E8, "uiInfo_s");
#endif

extern uiInfo_s uiInfoArray[MAX_UI_CONTEXTS];  // ui/ui_main.cpp

uiInfo_s *UI_GetInfo(LocalClientNum_t localClientNum);
bool UI_KeysBypassMenu(LocalClientNum_t localClientNum);
void UI_UpdateMouseScreenPosition(LocalClientNum_t localClientNum, int x, int y);
void UI_MouseEvent(LocalClientNum_t localClientNum, int x, int y);
int Display_MouseMove(LocalClientNum_t localClientNum, UiContext *dc);  // ui/ui_shared.cpp
