// ui/ui_emblem.cpp, Store build: the emblem editor's console commands, which UI_EmblemRegisterCmds registers (from
// 1403F2020): each comment gives the command, the server's address and the Store MP's.
#define T6_SOURCE "ui/ui_emblem.cpp"
#ifdef T6_STORE
#include <cstdlib>
#include <cstring>

#include "bgame/bg_unlockables_store.h"
#include "client/client.h"
#include "ui/ui_emblem.h"

int Sys_Milliseconds();

extern CompositeEmblemLayer s_emblem[MAX_EMBLEM_LAYERS];  // the emblem being edited
extern CompositeEmblemLayer *s_selected;
extern int s_selectedLayer;  // s_selected's; -1 after a bad one was asked for, which leaves s_selected as it was
extern CompositeEmblemLayer s_copiedLayer;
extern vec4_t s_recentColors[MAX_RECENT_COLORS];
extern vec4_t s_rgbTweakedColor;
extern int s_totalRecentSavedColors;
extern int s_scaleMode;  // scaleMode_t
extern short s_backgroundID;
extern fileshareUploadInfo_t s_uploadInfo;
extern bool s_emblemMoveUpRepeatEnabled;
extern bool s_emblemMoveDownRepeatEnabled;
extern bool s_emblemMoveLeftRepeatEnabled;
extern bool s_emblemMoveRightRepeatEnabled;
extern bool s_emblemScaleUpRepeatEnabled;
extern bool s_emblemScaleDownRepeatEnabled;
extern bool s_emblemRotateLeftRepeatEnabled;
extern bool s_emblemRotateRightRepeatEnabled;

// downloaded emblems
struct EmblemPoolEntry  // name made up
{
	unsigned char buffer[MAX_EMBLEM_LAYERS * sizeof(CompositeEmblemLayer)];
	uint64_t fileID;
	int timestamp;  // when it was last asked for
};
static_assert(sizeof(EmblemPoolEntry) == 0x590, "EmblemPoolEntry");
extern EmblemPoolEntry s_emblemPool[11];

static inline float ArgFloat(int argIndex)
{
	return static_cast<float>(atof(Cmd_Argv(argIndex)));
}
static inline int ArgInt(int argIndex)
{
	return atoi(Cmd_Argv(argIndex));
}
static inline float Clamp(float value, float low, float high)
{
	return value >= high ? high : value > low ? value : low;
}
static inline int ClampLayerIndex(int layer)
{
	return layer >= MAX_EMBLEM_LAYERS - 1 ? MAX_EMBLEM_LAYERS - 1 : layer <= 0 ? 0 : layer;
}
// names made up: parts of several commands
static inline void SelectLayer(int layer)
{
	if (static_cast<unsigned int>(layer) >= MAX_EMBLEM_LAYERS)
	{
		s_selectedLayer = -1;
		return;
	}
	s_selectedLayer = layer;
	s_selected = &s_emblem[layer];
}

// 00930360  bgame/bg_emblems.cpp:655 (inlined): white, where the server has a color for each icon
static inline float BG_EmblemsGetIconDefaultColor(short id)
{
	return id >= 0 && id < s_emblemSet->iconCount ? 1.0f : 0.0f;
}
static inline void SetIconDefaultColor(CompositeEmblemLayer *layer)
{
	const float color = BG_EmblemsGetIconDefaultColor(layer->icon);
	for (float &c : layer->color.v)
		c = color;
}

// 007081D0  ui/ui_emblem.cpp:157 (1403EE0B0): the emblem of that file, if it is here
unsigned char *UI_EmblemPool_Get(uint64_t fileID)
{
	for (EmblemPoolEntry &entry : s_emblemPool)
	{
		if (entry.fileID != fileID)
			continue;
		entry.timestamp = Sys_Milliseconds();
		return entry.buffer;
	}
	return nullptr;
}

// 00708220  ui/ui_emblem.cpp:171 (1403EE130): the selected one; the server's takes the layer
void UI_EmblemClampLayer()
{
	CompositeEmblemLayer *layer = s_selected;
	layer->pos.v[0] = Clamp(layer->pos.v[0], -1.0f, 1.0f);
	layer->pos.v[1] = Clamp(layer->pos.v[1], -1.0f, 1.0f);
	layer->scale.v[0] = Clamp(layer->scale.v[0], -6.0f, 6.0f);
	layer->scale.v[1] = Clamp(layer->scale.v[1], -6.0f, 6.0f);
	if (layer->angle >= 360.0f)
		layer->angle -= 360.0f;
	if (!(layer->angle >= 0.0f))
		layer->angle += 360.0f;
}

// 00708DF0  ui/ui_emblem.cpp:881 (1403EF5B0): emblemDuplicate, the layers between the selected one and the first empty
// one move over, which leaves a copy of the selected one beside it
void UI_EmblemDuplicate_f()
{
	const int purchased = BG_EmblemsGetPurchasedLayerCount(CONTROLLER_INDEX_0);
	const int layerCount = BG_EmblemsGetPurchasedLayerCount(CONTROLLER_INDEX_0);
	int empty = 0;
	for (int i = 0; i < layerCount; ++i)
		if (s_emblem[i].icon == -1)
			++empty;
	if (empty <= 0 || empty >= layerCount)
		return;
	int hole = 0;
	while (hole < purchased && s_emblem[hole].icon != -1)
		++hole;
	if (hole < s_selectedLayer)
	{
		memmove(&s_emblem[hole], &s_emblem[hole + 1],
		        static_cast<unsigned int>(s_selectedLayer - hole) * sizeof(CompositeEmblemLayer));
		--s_selectedLayer;
		s_selected = &s_emblem[s_selectedLayer];
		return;
	}
	for (int i = hole; i > s_selectedLayer; --i)
		s_emblem[i] = s_emblem[i - 1];
}

// 00709600  ui/ui_emblem.cpp:1328 (1403F0160): emblemClearUploadInfo
void UI_EmblemClearUploadInfo_f()
{
	memset(s_uploadInfo.description, 0, sizeof(s_uploadInfo.description));
	memset(s_uploadInfo.name, 0, sizeof(s_uploadInfo.name));
	memset(s_uploadInfo.fileName, 0, sizeof(s_uploadInfo.fileName));
	s_uploadInfo.numTags = 0;
}

// 00709660  ui/ui_emblem.cpp:1336 (1403F01C0): emblemSelect
void UI_EmblemSelect_f()
{
	SelectLayer(ArgInt(1));
}

// 007096A0  ui/ui_emblem.cpp:1350 (1403F0240): emblemReset
void UI_EmblemReset_f()
{
	if (s_selected)
		CL_CompositeResetLayer(s_selected);
}

// 007096C0  ui/ui_emblem.cpp:1358 (1403F0260): emblemClear
void UI_EmblemClear_f()
{
	if (s_selected)
		CL_CompositeClearLayer(s_selected);
}

// 007096E0  ui/ui_emblem.cpp:1366 (1403F0290): emblemDelete, after a bad emblemSelect s_selectedLayer is -1, and what
// is before s_emblem is written over (an original bug, as in the server)
void UI_EmblemDelete_f()
{
	if (s_selected)
		CL_CompositeShiftLayersUp(s_emblem, s_selectedLayer, MAX_EMBLEM_LAYERS);
}

// 00709700  ui/ui_emblem.cpp:1374 (1403F0320): emblemClearAll
void UI_EmblemClearAll_f()
{
	for (CompositeEmblemLayer &layer : s_emblem)
		CL_CompositeClearLayer(&layer);
	CL_CompositeClearLayer(&s_copiedLayer);
	memset(s_recentColors, 0, sizeof(s_recentColors));
	s_totalRecentSavedColors = 0;
}

// 00709750  ui/ui_emblem.cpp:1390 (1403F03B0): emblemClearClipboard
void UI_EmblemClearClipboard_f()
{
	CL_CompositeClearLayer(&s_copiedLayer);
}

// 00709760  ui/ui_emblem.cpp:1395 (1403F03F0): emblemRotate
void UI_EmblemRotate_f()
{
	if (!s_selected)
		return;
	s_selected->angle += ArgFloat(1);
	UI_EmblemClampLayer();
}

// 00709790  ui/ui_emblem.cpp:1405 (1403F0470): emblemMove
void UI_EmblemMove_f()
{
	if (!s_selected)
		return;
	s_selected->pos.v[0] += ArgFloat(1);
	s_selected->pos.v[1] += ArgFloat(2);
	UI_EmblemClampLayer();
}

// 007097E0  ui/ui_emblem.cpp:1457 (1403F0560): emblemScale
void UI_EmblemScale_f()
{
	if (!s_selected)
		return;
	s_selected->scale.v[0] += ArgFloat(1);
	s_selected->scale.v[1] += ArgFloat(2);
	UI_EmblemClampLayer();
}

// 00709830  ui/ui_emblem.cpp:1468 (1403F0650): emblemIcon, a layer without a size starts anew
void UI_EmblemIcon_f()
{
	if (!s_selected)
		return;
	s_selected->icon = static_cast<short>(ArgInt(1));
	if (s_selected->scale.v[0] == 0.0f || s_selected->scale.v[1] == 0.0f)
		CL_CompositeResetLayer(s_selected);
	SetIconDefaultColor(s_selected);
}

// 00709900  ui/ui_emblem.cpp:1481 (1403F0700): emblemSetSelectedLayerIconId
void UI_EmblemSetSelectedLayerIconId_f()
{
	if (!s_selected)
		return;
	const bool empty = s_selected->icon == -1;
	s_selected->icon = static_cast<short>(ArgInt(1));
	if (!empty)
		return;
	CL_CompositeResetLayer(s_selected);
	SetIconDefaultColor(s_selected);
}

// 007099D0  ui/ui_emblem.cpp:1500 (1403F0800): emblemSetEmptyBoxIconId
void UI_EmblemSetEmptyBoxIconId_f()
{
	if (s_selected)
		s_selected->icon = -2;
}

// 007099F0  ui/ui_emblem.cpp:1509 (1403F0820): emblemPalette
void UI_EmblemPalette_f()
{
	if (!s_selected)
		return;
	for (int i = 0; i < 4; ++i)
		s_selected->color.v[i] = ArgFloat(i + 1);
}

// 00709A60  ui/ui_emblem.cpp:1520 (1403F0990): emblemOutline
void UI_EmblemOutline_f()
{
	if (s_selected)
		s_selected->outline = ArgInt(1) > 0;
}

// 00709A90  ui/ui_emblem.cpp:1528 (1403F0A00): emblemToggleOutline
void UI_EmblemToggleOutline_f()
{
	if (s_selected)
		s_selected->outline = !s_selected->outline;
}

// 00709AB0  ui/ui_emblem.cpp:1536 (1403F0A20): emblemFlip
void UI_EmblemFlip_f()
{
	if (s_selected)
		s_selected->flip = ArgInt(1) > 0;
}

// 00709AE0  ui/ui_emblem.cpp:1544 (1403F0A90): emblemToggleFlip
void UI_EmblemToggleFlip_f()
{
	if (s_selected)
		s_selected->flip = !s_selected->flip;
}

// 00709B00  ui/ui_emblem.cpp:1554 (1403F0AB0): emblemIncreaseOpacity
void UI_EmblemLayerIncreaseOpacity_f()
{
	if (s_selected)
		s_selected->color.v[3] = Clamp(s_selected->color.v[3] + 0.01f, 0.0f, 1.0f);
}

// 00709B50  ui/ui_emblem.cpp:1564 (1403F0AF0): emblemDecreaseOpacity
void UI_EmblemLayerDecreaseOpacity_f()
{
	if (s_selected)
		s_selected->color.v[3] = Clamp(s_selected->color.v[3] - 0.01f, 0.0f, 1.0f);
}

// 00709BA0  ui/ui_emblem.cpp:1574 (1403F0B30): emblemSetOpacity
void UI_EmblemLayerSetOpacity_f()
{
	if (s_selected)
		s_selected->color.v[3] = Clamp(ArgFloat(1), 0.0f, 1.0f);
}

// 00709C20  ui/ui_emblem.cpp:1588 (1403F0BC0): emblemSetScaleMode
void UI_EmblemSetScaleMode_f()
{
	if (s_selected)
		s_scaleMode = ArgInt(1);
}

// 00709C40  ui/ui_emblem.cpp:1596 (1403F0C30): the selected layer goes there, the ones between move over
void UI_EmblemMoveLayer(ControllerIndex_t, int targetz)
{
	if (!s_selected)
		return;
	targetz = ClampLayerIndex(targetz);
	if (targetz == s_selectedLayer)
		return;
	const int step = targetz >= s_selectedLayer ? 1 : -1;
	const CompositeEmblemLayer moved = s_emblem[s_selectedLayer];
	for (int i = s_selectedLayer; i != targetz; i += step)
		s_emblem[i] = s_emblem[i + step];
	s_emblem[targetz] = moved;
	SelectLayer(targetz);
}

// 0070A790  ui/ui_emblem.cpp:1634 (1403F0D40): emblemSetLayerColorFromSwatch, row and column, neither checked; the
// numbers of rows and columns that follow are for the server's asserts
void UI_EmblemSetLayerColorFromSwatch_f()
{
	if (!s_selected)
		return;
	const int row = ArgInt(1), column = ArgInt(2);
	ArgInt(3);
	ArgInt(4);
	const unsigned char *swatch = s_emblemSwatchColors[0][static_cast<ptrdiff_t>(row) * 13 + column];
	for (int i = 0; i < 3; ++i)
		s_selected->color.v[i] = swatch[i] * (1.0f / 255.0f);
}

// 00709D90  ui/ui_emblem.cpp:1650 (1403F0ED0): emblemSetLayerColorRGB
void UI_EmblemSetLayerColorRGB_f()
{
	if (!s_selected)
		return;
	for (int i = 0; i < 3; ++i)
		s_selected->color.v[i] = ArgFloat(i + 1);
}

// 00709DE0  ui/ui_emblem.cpp:1660 (1403F0FF0): emblemSetSelectedRecentColor, the index isn't checked
void UI_EmblemSetSelectedRecentColor_f()
{
	if (!s_selected)
		return;
	CompositeEmblemLayer *layer = s_selected;
	layer->color = s_recentColors[ArgInt(1)];
}

// 00709E20  ui/ui_emblem.cpp:1667 (1403F1080): emblemSetRecentColorRGBA, put in front, unless it is there already
void UI_EmblemSetRecentColorRGBA_f()
{
	vec4_t color;
	for (int i = 0; i < 4; ++i)
		color.v[i] = ArgFloat(i + 1);
	if (!memcmp(&color, &s_recentColors[0], sizeof(color)))
		return;
	memmove(&s_recentColors[1], &s_recentColors[0], (MAX_RECENT_COLORS - 1) * sizeof(vec4_t));
	s_recentColors[0] = color;
	if (s_totalRecentSavedColors < MAX_RECENT_COLORS)
		++s_totalRecentSavedColors;
}

// 00709F10  ui/ui_emblem.cpp:1701 (1403F1260): emblemSetRGBTweakedColor, without a selected layer it reads address 4
// (an original bug, as in the server)
void UI_EmblemSetRGBTweakedColor_f()
{
	for (int i = 0; i < 3; ++i)
		s_rgbTweakedColor.v[i] = s_selected->color.v[i];
	s_rgbTweakedColor.v[3] = 1.0f;
}

// 00709F50  ui/ui_emblem.cpp:1737 (1403F12A0): emblemMoveLayer
void UI_EmblemMoveLayer_f()
{
	UI_EmblemMoveLayer(CONTROLLER_INDEX_0, ArgInt(1));
}

// 00709F70  ui/ui_emblem.cpp:1742 (1403F1300): emblemMoveLayerRelative
void UI_EmblemMoveLayerRelative_f()
{
	UI_EmblemMoveLayer(CONTROLLER_INDEX_0, ArgInt(1) + s_selectedLayer);
}

// 00709F90  ui/ui_emblem.cpp:1747 (1403F1360): emblemCopy, from the layer asked for to the selected one
void UI_EmblemCopy_f()
{
	if (!s_selected)
		return;
	const int layer = ClampLayerIndex(ArgInt(1));
	if (layer != s_selectedLayer)
		*s_selected = s_emblem[layer];
}

// 0070A010  ui/ui_emblem.cpp:1763 (1403F1410): emblemCopyLayer
void UI_EmblemCopyLayer_f()
{
	if (s_selected)
		s_copiedLayer = s_emblem[ClampLayerIndex(ArgInt(1))];
}

// 0070A090  ui/ui_emblem.cpp:1775 (1403F14C0): emblemPasteLayer, emblemRevertLayerChanges
void UI_EmblemRevertLayerChanges_f()
{
	if (s_selected)
		s_emblem[ClampLayerIndex(ArgInt(1))] = s_copiedLayer;
}

// 0070A110  ui/ui_emblem.cpp:1802 (1403F1570): emblemRevertColorChanges
void UI_EmblemRevertColorChanges_f()
{
	if (s_selected)
		s_selected->color = s_recentColors[0];
}

// 0070A150  ui/ui_emblem.cpp:1810 (1403F15C0): emblemBeginEdit
void UI_EmblemBeginEdit_f()
{
	clientUIActives[0].keyCatchers |= 0x80;
}

// 0070A160  ui/ui_emblem.cpp:1815 (1403F15D0): emblemEndEdit, Key_RemoveCatcher, inline
void UI_EmblemEndEdit_f()
{
	clientUIActives[0].keyCatchers &= ~0x80;
	if (!(clientUIActives[0].keyCatchers & KEYCATCH_UI))
		clientUIActives[0].flags &= ~0x40;
}

// 0070A170  ui/ui_emblem.cpp:1977 (1403F1860): emblemSelectBackground
void UI_EmblemSelectBackground_f()
{
	s_backgroundID = static_cast<short>(ArgInt(1));
}

// 0070A2A0  ui/ui_emblem.cpp:2001 (1403F18D0): emblemClearDefaults
void UI_EmblemClearDefaults_f()
{
	BG_EmblemsClearDefaults();
}

// 0070A2B0  ui/ui_emblem.cpp:2006 (1403F18E0): emblemSetAsDefault
void UI_EmblemSetAsDefault_f()
{
	const int minlevel = ArgInt(1), maxlevel = ArgInt(2);
	BG_EmblemsSetDefaultForLevel(minlevel, maxlevel, s_emblem, MAX_EMBLEM_LAYERS);
}

// 0070A2E0  ui/ui_emblem.cpp:2014 (1403F19F0): emblemSetFromDefault
void UI_EmblemSetFromDefault_f()
{
	BG_EmblemsGenerateDefault(CONTROLLER_INDEX_0, ArgInt(1), s_emblem, MAX_EMBLEM_LAYERS);
}

// 0070A340  ui/ui_emblem.cpp:2034 (1403F1C50): emblemLoadFromFile
void UI_EmblemLoadFromFile_f()
{
	if (Cmd_Argc() != 2)
		return;
	if (const unsigned char *layers = UI_EmblemPool_Get(_atoi64(Cmd_Argv(1))))
		memcpy(s_emblem, layers, sizeof(s_emblem));
}

// 0070A440  ui/ui_emblem.cpp:2089 (1403F1E80): emblemMoveUpRepeatEnabled
void UI_EmblemMoveUpRepeatEnabled_f()
{
	s_emblemMoveUpRepeatEnabled = true;
}

// 0070A450  ui/ui_emblem.cpp:2094 (1403F1E90): emblemMoveDownRepeatEnabled
void UI_EmblemMoveDownRepeatEnabled_f()
{
	s_emblemMoveDownRepeatEnabled = true;
}

// 0070A460  ui/ui_emblem.cpp:2099 (1403F1EA0): emblemMoveLeftRepeatEnabled
void UI_EmblemMoveLeftRepeatEnabled_f()
{
	s_emblemMoveLeftRepeatEnabled = true;
}

// 0070A470  ui/ui_emblem.cpp:2104 (1403F1EB0): emblemMoveRightRepeatEnabled
void UI_EmblemMoveRightRepeatEnabled_f()
{
	s_emblemMoveRightRepeatEnabled = true;
}

// 0070A480  ui/ui_emblem.cpp:2109 (1403F1EC0): emblemScaleUpRepeatEnabled
void UI_EmblemScaleUpRepeatEnabled_f()
{
	s_emblemScaleUpRepeatEnabled = true;
}

// 0070A490  ui/ui_emblem.cpp:2114 (1403F1ED0): emblemScaleDownRepeatEnabled
void UI_EmblemScaleDownRepeatEnabled_f()
{
	s_emblemScaleDownRepeatEnabled = true;
}

// 0070A4A0  ui/ui_emblem.cpp:2119 (1403F1EE0): emblemRotateLeftRepeatEnabled
void UI_EmblemRotateLeftRepeatEnabled_f()
{
	s_emblemRotateLeftRepeatEnabled = true;
}

// 0070A4B0  ui/ui_emblem.cpp:2124 (1403F1EF0): emblemRotateRightRepeatEnabled
void UI_EmblemRotateRightRepeatEnabled_f()
{
	s_emblemRotateRightRepeatEnabled = true;
}

// 0070A4C0  ui/ui_emblem.cpp:2129 (1403F1F00): emblemRepeatBttnsLooseFocus
void UI_EmblemRepeatBttnsLooseFocus_f()
{
	s_emblemMoveUpRepeatEnabled = false;
	s_emblemMoveDownRepeatEnabled = false;
	s_emblemMoveLeftRepeatEnabled = false;
	s_emblemMoveRightRepeatEnabled = false;
	s_emblemScaleUpRepeatEnabled = false;
	s_emblemScaleDownRepeatEnabled = false;
	s_emblemRotateLeftRepeatEnabled = false;
	s_emblemRotateRightRepeatEnabled = false;
}

// 0070A4F0  ui/ui_emblem.cpp:2142 (1403F1F40): emblemSetPosition
void UI_EmblemSetPosition_f()
{
	if (!s_selected)
		return;
	s_selected->pos.v[0] = ArgFloat(1);
	s_selected->pos.v[1] = ArgFloat(2);
	UI_EmblemClampLayer();
}
#endif
