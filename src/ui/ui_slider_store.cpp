// ui/ui_shared.cpp, Store builds. Slider positioning, capture and directional keys.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include <stdlib.h>
#include "client/client.h"
#include "ui/ui_item_input_store.h"

static float SliderStart(itemDef_s *item)
{
	const textDef_s *text = Item_GetTextDef(item);
	const float x = text->textalignx + item->window.rect.x;
	const int align = text->textAlignMode & 3;
	if (!align)
		return x;
	const float extra = item->window.rect.w - 100.0f;
	return (align == 1 ? extra * 0.5f : extra) + x;
}

static float SliderValue(ControllerIndex_t controllerIndex, itemDef_s *item)
{
	const char *value = item->profileVar
	    ? GamerProfile_GetVariableAsString(item->profileVar, controllerIndex)
	    : Dvar_GetVariantString(Dvar_FindVar(item->dvar));
	return (float)atof(value);
}

// 00722D90  ui/ui_shared.cpp:5160 (1404215D0)
float Item_Slider_ThumbPosition(LocalClientNum_t localClientNum, itemDef_s *item)
{
	const editFieldDef_s *edit = Item_GetEditFieldDef(item);
	if (!edit)
		return 0.0f;
	const float x = SliderStart(item);
	const auto controller = item->profileVar ? Com_LocalClient_GetControllerIndex(localClientNum) : INVALID_CONTROLLER_PORT;
	float value = SliderValue(controller, item);
	if (!(value >= edit->minVal))
		value = edit->minVal;
	else if (edit->maxVal < value)
		value = edit->maxVal;
	// B1320: equal endpoints leave a zero divisor.
	return (value - edit->minVal) / (edit->maxVal - edit->minVal) * 100.0f + x;
}

// 00724120  ui/ui_shared.cpp:6849 (140424D20)
void Scroll_Slider_SetThumbPos(UiContext *dc, itemDef_s *item)
{
	const editFieldDef_s *edit = Item_GetEditFieldDef(item);
	if (!edit)
		return;
	const float x = SliderStart(item);
	const ScreenPlacement *scr = &scrPlaceView[dc->contextIndex];
	float cursorX = ScrPlace_ApplyX(scr, dc->cursor.x, 4);
	if (s_hiResShot.active)
		cursorX = cursorX * s_hiResShot.scale[0] -
		          (float)cls.vidConfig.displayWidth * s_hiResShot.offset[0] * s_hiResShot.scale[0];

	float start = x + 6.0f, width = 88.0f, y = 0.0f, height = 0.0f;
	ScrPlace_ApplyRect(scr, &start, &y, &width, &height, item->window.rect.horzAlign, item->window.rect.vertAlign);
	const float distance = cursorX - start;
	if (distance >= -5.0f)
	{
		const float offset = distance > 0.0f ? (distance - width >= 0.0f ? width : distance) : 0.0f;
		const float value = (edit->maxVal - edit->minVal) * (offset / width) + edit->minVal;
		// B1321: dragging always targets the dvar, even on a profile slider.
		Item_SetDvar(item->dvar, va("%g", value));
	}
}

// 007242F0  ui/ui_shared.cpp:6895 (140424F90)
void Scroll_Slider_ThumbFunc(LocalClientNum_t, UiContext *dc, void *data)
{
	Scroll_Slider_SetThumbPos(dc, static_cast<scrollInfo_s *>(data)->item);
}

// 00724310  ui/ui_shared.cpp:6985 (140424FA0)
int Item_Slider_HandleKey(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, int key, int)
{
	const ControllerIndex_t controllerIndex = Com_LocalClient_GetControllerIndex(localClientNum);
	if ((!item->dvar && !item->profileVar) || !Item_ShouldHandleKey(dc, item, key))
		return 0;
	if (key == K_MOUSE1 || key == K_MOUSE2 || key == K_MOUSE3)
	{
		Scroll_Slider_SetThumbPos(dc, item);
		return 1;
	}

	const editFieldDef_s *edit = Item_GetEditFieldDef(item);
	if (!edit)
		return 0;
	const float step = (edit->maxVal - edit->minVal) * 0.05f;
	float value = SliderValue(controllerIndex, item);
	switch (key)
	{
	case K_DPAD_LEFT: case K_APAD_LEFT: case K_LEFTARROW: case K_PGUP:
		value -= step;
		if (!(value - edit->minVal >= 0.0f))
			value = edit->minVal;
		break;
	case K_DPAD_RIGHT: case K_APAD_RIGHT: case K_RIGHTARROW: case K_PGDN:
		value += step;
		if (!(edit->maxVal - value >= 0.0f))
			value = edit->maxVal;
		break;
	default:
		return 0;
	}
	if (item->profileVar)
		GamerProfile_SetVariableFromString_Internal(item->profileVar, controllerIndex, -1, va("%g", value));
	else
		Item_SetDvar(item->dvar, va("%g", value));
	return 1;
}
#endif
