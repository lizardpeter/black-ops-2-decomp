// ui/ui_shared.cpp: mouse capture and item-specific input in the Store builds.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include "t6_static.h"
#include "ui/ui_item_input_store.h"

using CaptureFunc = void (*)(LocalClientNum_t, UiContext *, void *);
T6_STATIC scrollInfo_s scrollInfo T6_AT("", "scrollInfo");
T6_STATIC itemDef_s *itemCapture T6_AT("", "itemCapture");
T6_STATIC CaptureFunc captureFunc T6_AT("", "captureFunc");
T6_STATIC void *captureData T6_AT("", "captureData");

int Item_ListBox_OverLB(LocalClientNum_t, UIContextIndex_t, itemDef_s *, float, float);
float Item_Slider_ThumbPosition(LocalClientNum_t, itemDef_s *);
void Scroll_ListBox_AutoFunc(LocalClientNum_t, UiContext *, void *);
void Scroll_ListBox_ThumbFunc(LocalClientNum_t, UiContext *, void *);
void Scroll_Slider_ThumbFunc(LocalClientNum_t, UiContext *, void *);
int Item_ListBox_HandleKey(LocalClientNum_t, UiContext *, itemDef_s *, int, int, int);
int Item_Slider_HandleKey(LocalClientNum_t, UiContext *, itemDef_s *, int, int);
int Item_YesNo_HandleKey(UiContext *, itemDef_s *, int);
int Item_Multi_HandleKey(UiContext *, itemDef_s *, int);
int Item_ProfileMulti_HandleKey(LocalClientNum_t, UiContext *, itemDef_s *, int);
int Item_DvarEnum_HandleKey(UiContext *, itemDef_s *, int);
int Item_Bind_HandleKey(LocalClientNum_t, UiContext *, itemDef_s *, int, int);
int UI_OwnerDrawHandleKey(int ownerDraw, int flags, int key);

// 0072ED80  Item_StartCapture (inlined)
static void Item_StartCapture(LocalClientNum_t client, UiContext *dc, itemDef_s *item, int key)
{
	if (item->type == ITEM_TYPE_LISTBOX)
	{
		const int over = Item_ListBox_OverLB(client, dc->contextIndex, item, dc->cursor.x, dc->cursor.y);
		if (over & (WINDOW_LB_LEFTARROW | WINDOW_LB_RIGHTARROW))
		{
			scrollInfo.nextScrollTime = (int)((unsigned)dc->realTime + 500);
			scrollInfo.nextAdjustTime = (int)((unsigned)dc->realTime + 150);
			scrollInfo.adjustValue = 500;
			scrollInfo.scrollDir = (over & WINDOW_LB_LEFTARROW) != 0;
			captureFunc = Scroll_ListBox_AutoFunc;
		}
		else if (over & WINDOW_LB_THUMB)
			captureFunc = Scroll_ListBox_ThumbFunc;
		else
			return;
	}
	else if (item->type == 8)
	{
		const UIContextIndex_t contextIndex = dc->contextIndex;
		const float x = dc->cursor.x, y = dc->cursor.y;
		const float position = Item_Slider_ThumbPosition(client, item);
		const rectDef_s &rect = item->window.rect;
		const rectDef_s thumb = {position - 5.0f, rect.y - 2.0f, 10.0f, 20.0f, rect.horzAlign, rect.vertAlign};
		if (!Rect_ContainsPoint(contextIndex, &thumb, x, y))
			return;
		captureFunc = Scroll_Slider_ThumbFunc;
	}
	else
		return;

	scrollInfo.item = item;
	scrollInfo.scrollKey = key;
	if (captureFunc != Scroll_ListBox_AutoFunc)
	{
		scrollInfo.xStart = dc->cursor.x;
		scrollInfo.yStart = dc->cursor.y;
	}
	itemCapture = item;
	captureData = &scrollInfo;
}

// 0072EEB0  ui/ui_shared.cpp:7041 (140425290)
int Item_HandleKey(LocalClientNum_t client, UiContext *dc, itemDef_s *item, int key, int down)
{
	if (itemCapture)
	{
		itemCapture = nullptr;
		captureFunc = nullptr;
		captureData = nullptr;
	}
	else if (down && (key == K_MOUSE1 || key == K_MOUSE2 || key == K_MOUSE3))
		Item_StartCapture(client, dc, item, key);
	if (!down)
		return 0;

	switch (item->type)
	{
	case ITEM_TYPE_LISTBOX:
		return Item_ListBox_HandleKey(client, dc, item, key, down, 0);
	case 6: case 20:
		return UI_OwnerDrawHandleKey(item->window.ownerDraw, item->window.ownerDrawFlags, key);
	case 8:
		return Item_Slider_HandleKey(client, dc, item, key, down);
	case 9:
		return Item_YesNo_HandleKey(dc, item, key);
	case 10:
		return Item_Multi_HandleKey(dc, item, key);
	case 11:
		return Item_DvarEnum_HandleKey(dc, item, key);
	case 12: case 16:
		return Item_Bind_HandleKey(client, dc, item, key, down);
	case 22:
		return Item_ProfileMulti_HandleKey(client, dc, item, key);
	default:
		return 0;
	}
}
#endif
