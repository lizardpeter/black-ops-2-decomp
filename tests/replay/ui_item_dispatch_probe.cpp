#include "ui_choice_fixture.h"

int Item_HandleKey(LocalClientNum_t, UiContext *, itemDef_s *, int, int);
using CaptureFunc = void (*)(LocalClientNum_t, UiContext *, void *);
scrollInfo_s scrollInfo;
itemDef_s *itemCapture;
CaptureFunc captureFunc;
void *captureData;

void Scroll_ListBox_AutoFunc(LocalClientNum_t, UiContext *, void *) { s.result = 1; }
void Scroll_ListBox_ThumbFunc(LocalClientNum_t, UiContext *, void *) { s.result = 2; }
void Scroll_Slider_ThumbFunc(LocalClientNum_t, UiContext *, void *) { s.result = 3; }

namespace
{
int over;
int MS Over(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item, float x, float y)
{
	if (item != &s.item || x != s.dc.cursor.x || y != s.dc.cursor.y)
		std::abort();
	s.calls[s.used++] = {10, client, index};
	return over;
}
float MS Thumb(LocalClientNum_t client, itemDef_s *item)
{
	s.calls[s.used++] = {11, client, item == &s.item};
	return s.thumb;
}
int MS List(LocalClientNum_t client, UiContext *dc, itemDef_s *item, int key, int down, int force)
{
	if (client != LOCAL_CLIENT_0 || dc != &s.dc || item != &s.item || force)
		std::abort();
	s.calls[s.used++] = {12, key, down};
	return 12;
}
int MS Slider(LocalClientNum_t client, UiContext *dc, itemDef_s *item, int key, int)
{
	// The final argument is dead in the Store slider handler.
	if (client != LOCAL_CLIENT_0 || dc != &s.dc || item != &s.item)
		std::abort();
	s.calls[s.used++] = {13, key, 0};
	return 13;
}
int MS Bind(LocalClientNum_t client, UiContext *dc, itemDef_s *item, int key, int down)
{
	if (client != LOCAL_CLIENT_0 || dc != &s.dc || item != &s.item)
		std::abort();
	s.calls[s.used++] = {14, key, down};
	return 14;
}
int MS Owner(int owner, int, int key)
{
	// UI_OwnerDrawHandleKey reads the owner and key, ignoring flags.
	s.calls[s.used++] = {15, owner, key};
	return 15;
}
}

int Item_ListBox_OverLB(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item, float x, float y)
{
	return Over(c, i, item, x, y);
}
float Item_Slider_ThumbPosition(LocalClientNum_t c, itemDef_s *item) { return Thumb(c, item); }
int Item_ListBox_HandleKey(LocalClientNum_t c, UiContext *dc, itemDef_s *item, int key, int down, int force)
{
	return List(c, dc, item, key, down, force);
}
int Item_Slider_HandleKey(LocalClientNum_t c, UiContext *dc, itemDef_s *item, int key, int down)
{
	return Slider(c, dc, item, key, down);
}
int Item_Bind_HandleKey(LocalClientNum_t c, UiContext *dc, itemDef_s *item, int key, int down)
{
	return Bind(c, dc, item, key, down);
}
int UI_OwnerDrawHandleKey(int owner, int flags, int key) { return Owner(owner, flags, key); }
extern "C" void *DispatchHook(int i)
{
	void *hooks[] = {(void *)Over, (void *)Thumb, (void *)List, (void *)Slider, (void *)Bind, (void *)Owner};
	return hooks[i];
}

extern "C" int CheckDispatch(unsigned char *image, unsigned *layout, unsigned rva, unsigned seed)
{
	auto *info = (scrollInfo_s *)(image + layout[0]);
	auto *capture = (itemDef_s **)(image + layout[1]);
	auto *data = (void **)(image + layout[2]);
	auto *func = (void **)(image + layout[3]);
	CaptureFunc callbacks[] = {Scroll_ListBox_AutoFunc, Scroll_ListBox_ThumbFunc, Scroll_Slider_ThumbFunc};
	static const int types[] = {4, 8, 9, 10, 11, 12, 16, 20, 22, 6, 4, 8};
	static const int keys[] = {13, 22, 23, 30, 31, 156, 157, 163, 164, 200, 201, 202};
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		s.item.type = next(4) ? types[next(12)] : next(40);
		s.item.dataType = s.item.type;
		s.item.window.dynamicFlags[0] = next(3) ? 6 : next(32);
		s.item.window.ownerDraw = next(400);
		s.item.window.rect = {10, next(400) / 7.f, 30, 40, next(10), next(10)};
		s.item.dvar = "current";
		s.item.profileVar = "option";
		s.item.typeData.textDef = &s.text;
		s.text.textTypeData.focusItemDef = &s.focus;
		if (s.item.type == 11)
		{
			s.focus.focusTypeData.enumDvar = &s.enumeration;
			s.enumeration.enumDvarName = "enum";
			s.domain.type = DVAR_TYPE_ENUM;
			s.domain.domain.enumeration.stringCount = 4;
			s.index = next(4);
			s.hasDomain = 1;
		}
		else if (s.item.type == 10 || s.item.type == 22)
		{
			s.focus.focusTypeData.multi = &s.multi;
			s.multi.strDef = 1;
			s.multi.count = 2;
			s.multi.dvarList[0] = s.multi.dvarStr[0] = "1";
			s.multi.dvarList[1] = s.multi.dvarStr[1] = "0";
		}
		s.value = next(2) ? "1" : "0";
		s.exists = next(2);
		s.inside = next(2);
		s.thumb = next(640) / 11.f;
		s.dc.realTime = seed % 7 ? next(65536) : 0x7ffffff0;
		s.dc.cursor = {next(640) / 3.f, next(480) / 5.f};
		s.dc.isCursorVisible = next(2);
		over = next(8) << 8;
		const int key = next(2) ? 200 + next(3) : keys[next(12)];
		const int down = next(4);
		const bool active = !next(3);
		if (!pass)
		{
			std::memset(info, 0x55, sizeof(*info));
			*capture = active ? &s.item : nullptr;
			*data = active ? info : nullptr;
			*func = active ? image + layout[4] : nullptr;
			s.result = ((int (MS *)(LocalClientNum_t, UiContext *, itemDef_s *, int, int))(image + rva))(
			    LOCAL_CLIENT_0, &s.dc, &s.item, key, down);
			std::memcpy(&expected, &s, sizeof(s));
		}
		else
		{
			std::memset(&scrollInfo, 0x55, sizeof(scrollInfo));
			itemCapture = active ? &s.item : nullptr;
			captureData = active ? &scrollInfo : nullptr;
			captureFunc = active ? callbacks[0] : nullptr;
			s.result = Item_HandleKey(LOCAL_CLIENT_0, &s.dc, &s.item, key, down);
		}
	}
	if (std::memcmp(&s, &expected, sizeof(s))) return 1;
	if (std::memcmp(info, &scrollInfo, sizeof(scrollInfo))) return 2;
	if (itemCapture != *capture || *data != (captureData ? info : nullptr)) return 3;
	if (captureData && captureData != &scrollInfo) return 4;
	if (!captureFunc) return *func != nullptr;
	for (int i = 0; i < 3; ++i)
		if (captureFunc == callbacks[i])
			return *func != image + layout[4 + i];
	return 5;
}
