#include "client/client.h"
#include "ui/ui_shared.h"
#include "universal/dvar.h"
#include "universal/q_shared.h"
#include <cstdarg>
#include <cstring>
#define MS __attribute__((ms_abi))

ScreenPlacement scrPlaceView[MAX_UI_CONTEXTS];
HiResShot s_hiResShot;
clientStatic_t cls;

int Rect_ContainsPoint(UIContextIndex_t, const rectDef_s *, float, float);
int Item_ListBox_OverLB(LocalClientNum_t, UIContextIndex_t, itemDef_s *, float, float);
int Item_ListBox_GetIndexForMouse(UIContextIndex_t, itemDef_s *, float, float);
void Item_ListBox_ModalSelection(LocalClientNum_t, UIContextIndex_t, itemDef_s *, int, int);
void Item_ListBox_MouseEnter(LocalClientNum_t, UIContextIndex_t, itemDef_s *, float, float);

namespace
{
struct State
{
	int result, count, visible, exists, used;
	struct Call { int kind, a, b, c, d; } calls[128];
	itemDef_s item;
	textDef_s text;
	focusItemDef_s focus;
	listBoxDef_s list;
};
State s, expected;
dvar_t dvar;
char formatted[2];

int MS Count(LocalClientNum_t client, UIContextIndex_t, float id, listBoxDef_s *list)
{
	s.calls[s.used++] = {1, client, id == s.list.special, list == &s.list, s.item.window.dynamicFlags[0]};
	return s.count;
}
int MS View(LocalClientNum_t client, UIContextIndex_t, itemDef_s *item)
{
	s.calls[s.used++] = {2, client, item == &s.item, s.list.mousePos, 0};
	return s.visible;
}
void MS Cursor(LocalClientNum_t client, UIContextIndex_t, itemDef_s *item, int max, int view, int pos)
{
	s.calls[s.used++] = {3, client, max, view, pos};
	s.list.cursorPos[0] = pos;
}
char *MS Format(const char *format, int index)
{
	s.calls[s.used++] = {4, !std::strcmp(format, "%i"), index, 0, 0};
	formatted[0] = '0' + index;
	return formatted;
}
dvar_t *MS Find(const char *name)
{
	s.calls[s.used++] = {5, !std::strcmp(name, "fsPrivateSlotCol"), 0, 0, 0};
	return s.exists ? &dvar : nullptr;
}
const dvar_t *MS Register(const char *name, const char *value, unsigned flags)
{
	s.calls[s.used++] = {6, !std::strcmp(name, "fsPrivateSlotCol"), value[0], (int)flags, 0};
	return &dvar;
}
void MS Set(const dvar_t *var, const char *value, DvarSetSource source)
{
	s.calls[s.used++] = {7, var == &dvar, value[0], source, 0};
}
const dvar_t *MS ByName(const char *name, const char *value, DvarSetSource source)
{
	s.calls[s.used++] = {8, !std::strcmp(name, "fsPrivateSlotCol"), value[0], source, 0};
	return &dvar;
}
}

extern "C" void *MouseHook(int i)
{
	void *hooks[] = {(void *)Count, (void *)View, (void *)Cursor, (void *)Format,
	                 (void *)Find, (void *)Register, (void *)Set, (void *)ByName};
	return hooks[i];
}
int UI_FeederCount(LocalClientNum_t c, UIContextIndex_t i, float id, listBoxDef_s *list) { return Count(c, i, id, list); }
int Item_ListBox_Viewmax(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item) { return View(c, i, item); }
void Item_ListBox_SetCursorPos(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item, int max, int view, int pos)
{
	Cursor(c, i, item, max, view, pos);
}
char *va(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	int index = va_arg(args, int);
	va_end(args);
	return Format(format, index);
}
dvar_t *Dvar_FindMalleableVar(const char *name) { return Find(name); }
const dvar_t *_Dvar_RegisterString(const char *n, const char *v, unsigned f) { return Register(n, v, f); }
void Dvar_SetFromStringFromSource(const dvar_t *d, const char *v, DvarSetSource src) { Set(d, v, src); }
const dvar_t *Dvar_SetFromStringByNameFromSource(const char *n, const char *v, DvarSetSource src, unsigned)
{
	return ByName(n, v, src);
}

extern "C" int CheckMouse(unsigned char *image, unsigned *layout, unsigned rva, unsigned op, unsigned seed)
{
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		auto client = next(2) ? LOCAL_CLIENT_0 : (LocalClientNum_t)-1;
		auto index = UI_CONTEXT_0;
		auto *item = &s.item;
		item->dataType = ITEM_TYPE_LISTBOX;
		item->typeData.textDef = &s.text;
		s.text.textTypeData.focusItemDef = &s.focus;
		s.focus.focusTypeData.listBox = op == 4 && seed % 37 == 0 ? nullptr : &s.list;
		s.count = next(40);
		s.visible = next(12);
		s.exists = next(2);
		s.list.noScrollBars = !next(6);
		s.list.special = next(2) ? 80.5f : (float)next(100);
		s.list.startPos[0] = next(18);
		s.list.endPos[0] = s.list.startPos[0] + next(18);
		s.list.mousePos = next(25) - 2;
		s.list.cursorPos[0] = next(25);
		s.list.notselectable = !next(4);
		s.list.elementWidth = (next(50) + 1) / 3.f;
		s.list.elementHeight = (next(40) + 1) / 3.f;
		if (seed % 31 == 0) s.list.elementWidth = s.list.elementHeight = 0;
		s.list.drawPadding = next(8);
		s.list.numColumns = next(7);
		for (int i = 0; i < 6; ++i)
		{
			s.list.columnInfo[i].elementStyle = next(2);
			s.list.columnInfo[i].rect = {i * 25.f, (float)next(8), 20.f + next(16), 75, 0, 0};
		}
		item->window.staticFlags = next(2) ? WINDOW_HORIZONTAL : 0;
		item->window.dynamicFlags[0] = next(65536);
		item->window.modal = next(2);
		auto &rect = item->window.rect;
		rect = {(next(900) - 300) / 7.f, (next(750) - 200) / 5.f, (next(500) + 100) / 3.f, (next(500) + 100) / 3.f, 0, 0};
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
		float x = rect.x + (next(2400) - 200) / 10.f;
		float y = rect.y + (next(2400) - 200) / 10.f;
		if (seed % 4 == 1) x = rect.x + rect.w - next(17);
		if (seed % 4 == 2) y = rect.y + rect.h - next(17);
		if (seed % 4 == 3) { x = rect.x + next(80); y = rect.y + next(40); }

		auto *fn = image + rva;
		switch (op)
		{
		case 0:
			s.result = pass ? Rect_ContainsPoint(index, &rect, x, y)
			             : ((int (MS *)(UIContextIndex_t, const rectDef_s *, float, float))fn)(index, &rect, x, y);
			break;
		case 1:
			s.result = pass ? Item_ListBox_OverLB(client, index, item, x, y)
			             : ((int (MS *)(LocalClientNum_t, UIContextIndex_t, itemDef_s *, float, float))fn)(client, index, item, x, y);
			break;
		case 2:
			s.result = pass ? Item_ListBox_GetIndexForMouse(index, item, x, y)
			             : ((int (MS *)(UIContextIndex_t, itemDef_s *, float, float))fn)(index, item, x, y);
			break;
		case 3:
			if (pass) Item_ListBox_ModalSelection(client, index, item, (int)x, (int)y);
			else ((void (MS *)(LocalClientNum_t, UIContextIndex_t, itemDef_s *, int, int))fn)(client, index, item, (int)x, (int)y);
			break;
		case 4:
			if (pass) Item_ListBox_MouseEnter(client, index, item, x, y);
			else ((void (MS *)(LocalClientNum_t, UIContextIndex_t, itemDef_s *, float, float))fn)(client, index, item, x, y);
			break;
		}
		if (!pass) expected = s;
	}
	const auto *want = reinterpret_cast<const unsigned char *>(&expected);
	const auto *got = reinterpret_cast<const unsigned char *>(&s);
	for (unsigned i = 0; i < sizeof(s); ++i)
		if (want[i] != got[i]) return i + 1;
	return 0;
}
