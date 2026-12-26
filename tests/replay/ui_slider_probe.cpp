#include "client/client.h"
#include "ui_choice_fixture.h"

ScreenPlacement scrPlaceView[MAX_UI_CONTEXTS];
HiResShot s_hiResShot;
clientStatic_t cls;

float Item_Slider_ThumbPosition(LocalClientNum_t, itemDef_s *);
void Scroll_Slider_SetThumbPos(UiContext *, itemDef_s *);
void Scroll_Slider_ThumbFunc(LocalClientNum_t, UiContext *, void *);
int Item_Slider_HandleKey(LocalClientNum_t, UiContext *, itemDef_s *, int, int);

extern "C" int CheckSlider(unsigned char *image, unsigned *layout, unsigned rva, unsigned op, unsigned seed)
{
	static const char *values[] = {"", "-12", "456", "1.5", "NaN", "30", "5.5", "0", "-inf", "7.25", "100", "64"};
	static const int keys[] = {13, 22, 23, 30, 31, 156, 157, 163, 164, 200, 201, 202, 9, 191, 0, -1};
	void *original = image + rva;
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		clientGameStates[0].controllerIndex = (ControllerIndex_t)next(4);
		clientGameStates[0].localClientNum = next(3) ? LOCAL_CLIENT_0 : (LocalClientNum_t)-1;
		std::memcpy(image + layout[3], clientGameStates, sizeof(clientGameStates));
		s.dc.cursor = {next(640) / 3.f, next(480) / 7.f};
		s.dc.isCursorVisible = next(3);
		s.inside = next(2);
		s.value = values[next(12)];
		s.exists = next(4);
		s.var.current.integer = next(256);
		s.item.window.dynamicFlags[0] = next(4) ? 6 : next(32);
		s.item.dvar = next(4) ? "current" : next(2) ? "" : nullptr;
		s.item.profileVar = next(2) ? "preference" : nullptr;
		s.item.dataType = next(5) ? 8 : next(30);
		s.item.typeData.textDef = &s.text;
		s.text.textTypeData.focusItemDef = &s.focus;
		s.focus.focusTypeData.editField = next(7) ? &s.edit : nullptr;
		s.edit.minVal = (next(90) - 75) / 7.f;
		s.edit.maxVal = (next(640) - 32) / 5.f;
		if (seed % 29 == 0) s.edit.maxVal = s.edit.minVal;
		s.text.textAlignMode = next(16);
		s.text.textalignx = (next(180) - 60) / 9.f;
		auto &rect = s.item.window.rect;
		rect = {(next(400) - 200) / 4.f, 20, next(600) / 3.f, 20, 0, 0};
		ScreenPlacement &scr = scrPlaceView[0];
		scr = {};
		scr.hudSplitscreenScale = 1;
		for (int i = 0; i < 2; ++i)
			scr.scaleVirtualToFull[i] = scr.scaleVirtualToReal[i] = 1;
		if (seed % 5 == 0)
		{
			rect.horzAlign = next(11);
			rect.vertAlign = next(11);
			float fields[31];
			for (float &v : fields) v = (next(40) + 1) / 13.f;
			std::memcpy(&scr, fields, sizeof(scr));
		}
		s_hiResShot.active = seed % 3 == 0;
		for (int i = 0; i < 2; ++i)
		{
			s_hiResShot.scale[i] = (next(30) + 1) / 5.f;
			s_hiResShot.offset[i] = next(7) / 3.f;
		}
		cls.vidConfig.displayWidth = next(4096);
		cls.vidConfig.displayHeight = next(4096);
		std::memcpy(image + layout[0], &scr, sizeof(scr));
		std::memcpy(image + layout[1], &s_hiResShot, sizeof(s_hiResShot));
		std::memcpy(image + layout[2], &cls.vidConfig.displayWidth, 8);
		scrollInfo_s scroll = {};
		scroll.item = &s.item;
		const int key = seed % 5 ? keys[next(16)] : next(256);
		const int down = next(2);
		switch (op)
		{
		case 0:
			s.thumb = pass ? Item_Slider_ThumbPosition(LOCAL_CLIENT_0, &s.item)
			               : ((float (MS *)(LocalClientNum_t, itemDef_s *))original)(LOCAL_CLIENT_0, &s.item);
			break;
		case 1:
			if (pass) Scroll_Slider_SetThumbPos(&s.dc, &s.item);
			else ((void (MS *)(UiContext *, itemDef_s *))original)(&s.dc, &s.item);
			break;
		case 2:
			if (pass) Scroll_Slider_ThumbFunc(LOCAL_CLIENT_0, &s.dc, &scroll);
			else ((void (MS *)(LocalClientNum_t, UiContext *, void *))original)(LOCAL_CLIENT_0, &s.dc, &scroll);
			break;
		case 3:
			s.result = pass ? Item_Slider_HandleKey(LOCAL_CLIENT_0, &s.dc, &s.item, key, down)
			                : ((int (MS *)(LocalClientNum_t, UiContext *, itemDef_s *, int, int))original)(
			                      LOCAL_CLIENT_0, &s.dc, &s.item, key, down);
			break;
		}
		if (!pass)
			std::memcpy(&expected, &s, sizeof(s));
	}
	return std::memcmp(&s, &expected, sizeof(s));
}
