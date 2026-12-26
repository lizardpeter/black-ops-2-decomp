// ui/ui_shared.cpp, Store builds: menu hit testing and list box hover/selection.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include <xmmintrin.h>
#include "client/client.h"
#include "ui/ui_shared.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"

#ifdef T6_STORE_SP
const dvar_t *Dvar_SetFromStringByNameFromSource(const char *name, const char *value, DvarSetSource source, unsigned flags);
#else
const dvar_t *_Dvar_RegisterString(const char *name, const char *value, unsigned flags);
void Dvar_SetFromStringFromSource(const dvar_t *dvar, const char *value, DvarSetSource source);
#endif

enum { SCROLLBAR_SIZE = 16 };

// The mouse uses full-screen scaling regardless of the rect's own alignment.
static void PlaceMouseAndRect(UIContextIndex_t contextIndex, float &x, float &y, rectDef_s &rect)
{
	const ScreenPlacement *scr = &scrPlaceView[contextIndex];
	x = scr->hudSplitscreenScale * x * scr->scaleVirtualToFull[0] + scr->realViewportBase[0];
	y = scr->hudSplitscreenScale * y * scr->scaleVirtualToFull[1] + scr->realViewportBase[1];
	if (s_hiResShot.active)
	{
		x = x * s_hiResShot.scale[0] - (float)cls.vidConfig.displayWidth * s_hiResShot.offset[0] * s_hiResShot.scale[0];
		y = y * s_hiResShot.scale[1] - (float)cls.vidConfig.displayHeight * s_hiResShot.scale[1] * s_hiResShot.offset[1];
	}
	ScrPlace_ApplyRect(scr, &rect.x, &rect.y, &rect.w, &rect.h, rect.horzAlign, rect.vertAlign);
}

// 0071EDE0  ui/ui_shared.cpp:951 (140418210)
int Rect_ContainsPoint(UIContextIndex_t contextIndex, const rectDef_s *rect, float x, float y)
{
	rectDef_s screen = *rect;
	PlaceMouseAndRect(contextIndex, x, y, screen);
	return x >= screen.x && !(x > screen.x + screen.w) && y >= screen.y && !(y > screen.y + screen.h);
}

// 007286E0  ui/ui_shared.cpp:5221 (1404217A0)
int Item_ListBox_OverLB(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item, float x, float y)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	UI_FeederCount(localClientNum, contextIndex, list->special, list);
	if (list->noScrollBars)
		return 0;

	const rectDef_s &rect = item->window.rect;
	const bool horizontal = (item->window.staticFlags & WINDOW_HORIZONTAL) != 0;
	rectDef_s hit = {rect.x, rect.y, SCROLLBAR_SIZE, SCROLLBAR_SIZE, rect.horzAlign, rect.vertAlign};
	if (horizontal)
		hit.y = rect.y + rect.h - SCROLLBAR_SIZE;
	else
		hit.x = rect.x + rect.w - SCROLLBAR_SIZE;
	if (Rect_ContainsPoint(contextIndex, &hit, x, y))
		return WINDOW_LB_LEFTARROW;

	float &pos = horizontal ? hit.x : hit.y;
	float &size = horizontal ? hit.w : hit.h;
	const float start = horizontal ? rect.x : rect.y;
	const float end = start + (horizontal ? rect.w : rect.h) - SCROLLBAR_SIZE;
	pos = end;
	if (Rect_ContainsPoint(contextIndex, &hit, x, y))
		return WINDOW_LB_RIGHTARROW;
	const float thumb = Item_ListBox_ThumbPosition(localClientNum, contextIndex, item);
	pos = thumb;
	if (Rect_ContainsPoint(contextIndex, &hit, x, y))
		return WINDOW_LB_THUMB;
	pos = start + SCROLLBAR_SIZE;
	size = thumb - pos;
	if (Rect_ContainsPoint(contextIndex, &hit, x, y))
		return WINDOW_LB_PGUP;
	pos = thumb + SCROLLBAR_SIZE;
	size = end;  // B1302: the original uses the far coordinate as an extent.
	return Rect_ContainsPoint(contextIndex, &hit, x, y) ? WINDOW_LB_PGDN : 0;
}

// 00722FA0  ui/ui_shared.cpp:5310 (140421A80)
int Item_ListBox_GetIndexForMouse(UIContextIndex_t contextIndex, itemDef_s *item, float x, float y)
{
	const listBoxDef_s *list = Item_GetListBoxDef(item);
	rectDef_s cell = item->window.rect;
	cell.w = list->elementWidth;
	cell.h = list->elementHeight;
	PlaceMouseAndRect(contextIndex, x, y, cell);
	const float index = item->window.staticFlags & WINDOW_HORIZONTAL
	                  ? (x - cell.x) / cell.w : (y - 2.0f - cell.y) / cell.h;
	// B1303: division by an empty cell is unchecked. CVTTSS2SI gives INT_MIN in that case.
	int offset = _mm_cvttss_si32(_mm_set_ss(index));
	if (offset != (int)0x80000000u && (float)offset > index)
		--offset;
	return (int)((unsigned)list->startPos[contextIndex] + (unsigned)offset);
}

// 0072DC40  ui/ui_shared.cpp:5385 (140421C50)
void Item_ListBox_ModalSelection(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item,
                                 int x, int y)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	if ((int)list->special == 80)
	{
		const rectDef_s &rect = item->window.rect;
		rectDef_s column = rect;
		column.w = list->columnInfo[0].rect.w;  // B1304: reused for all three columns.
		for (int i = 0; i < 3; ++i)
		{
			column.x = rect.x + list->columnInfo[i].rect.x;
			column.y = rect.y + list->columnInfo[i].rect.y;
			if (!Rect_ContainsPoint(contextIndex, &column, (float)x, (float)y))
				continue;
			const char *value = va("%i", i);
#ifdef T6_STORE_SP
			Dvar_SetFromStringByNameFromSource("fsPrivateSlotCol", value, DVAR_SOURCE_EXTERNAL, DVAR_EXTERNAL);
#else
			if (const dvar_t *dvar = Dvar_FindMalleableVar("fsPrivateSlotCol"))
				Dvar_SetFromStringFromSource(dvar, value, DVAR_SOURCE_EXTERNAL);
			else
				_Dvar_RegisterString("fsPrivateSlotCol", value, DVAR_EXTERNAL);
#endif
			break;
		}
	}

	if (!list || list->mousePos == list->cursorPos[contextIndex])
		return;
	const int cursor = list->mousePos;
	const int max = Item_ListBox_MaxScroll(localClientNum, contextIndex, item);
	const int view = Item_ListBox_Viewmax(localClientNum, contextIndex, item);
	if (!list->notselectable && cursor >= 0 && cursor < UI_FeederCount(localClientNum, contextIndex, list->special, list))
		Item_ListBox_SetCursorPos(localClientNum, contextIndex, item, max, view, cursor);
}

// 0072DD70  ui/ui_shared.cpp:5416 (140421E30)
void Item_ListBox_MouseEnter(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item, float x, float y)
{
	listBoxDef_s *list = Item_GetListBoxDef(item);
	if (!list)
		return;
	int &flags = item->window.dynamicFlags[contextIndex];
	flags &= ~WINDOW_LB_MASK;
	flags |= Item_ListBox_OverLB(localClientNum, contextIndex, item, x, y);
	if (flags & WINDOW_LB_MASK)
		return;

	const auto hover = [&](const rectDef_s &hit) {
		if (!Rect_ContainsPoint(contextIndex, &hit, x, y))
			return;
		const int index = Item_ListBox_GetIndexForMouse(contextIndex, item, x, y);
		list->mousePos = index < list->endPos[contextIndex] ? index : list->endPos[contextIndex];
		if (item->window.modal)
			Item_ListBox_ModalSelection(localClientNum, contextIndex, item, (int)x, (int)y);
	};
	const rectDef_s &rect = item->window.rect;
	rectDef_s hit = rect;
	if (item->window.staticFlags & WINDOW_HORIZONTAL)
	{
		for (int i = 0; i < list->numColumns; ++i)
		{
			const columnInfo_s &col = list->columnInfo[i];
			if (col.elementStyle != 1)
				continue;
			hit.x = col.rect.x + rect.x;
			hit.y = col.rect.y + rect.y;
			hit.w = col.rect.w - (float)list->drawPadding;
			hit.h = col.rect.h;
			hover(hit);
		}
	}
	else
	{
		if (!list->noScrollBars)
			hit.w -= SCROLLBAR_SIZE;
		hover(hit);
	}
}
#endif
