#include "universal/q_shared.h"
#include "ui/ui_shared.h"
#include <cstring>

#define MS __attribute__((ms_abi))
bool UI_OverrideKeyPress(LocalClientNum_t, UIContextIndex_t, itemDef_s *, int);
void UI_AddToFeeder(itemDef_s *, const char *, int, const char *[]);
void UI_AddToFeederExtended(itemDef_s *, const char *, const char *, bool, int, const char *[]);
void UI_ClearFeeder(UIContextIndex_t, itemDef_s *, bool);

namespace
{
struct State
{
	int result, used;
	struct Call { int op, a, b, c, d; float id; } calls[24];
	listBoxDef_s list;
	MenuRow rows[8];
	MenuCell cells[8][16];
	char names[8][32], focus[8][32], text[8][16][32];
};
State s, expected;
itemDef_s source, item;
menuDef_t menu;
textDef_s text;
focusItemDef_s focus;
int view;
void *copy;
const char *values[] = {nullptr, "", "MISSING", "test", "1", "localize", "abcdefghijklmnopqrstuvwxyz0123456789"};

int MS Count(LocalClientNum_t client, UIContextIndex_t, float id, listBoxDef_s *list)
{
	s.calls[s.used++] = {1, client, list == &s.list, 0, 0, id};
	return s.list.rowCount;
}
int MS View(LocalClientNum_t client, UIContextIndex_t, itemDef_s *target)
{
	s.calls[s.used++] = {2, client, target == &item, 0, 0, 0};
	return view;
}
void MS Set(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *target, int count, int visible, int pos)
{
	s.calls[s.used++] = {3, client, count, visible, pos, (float)(target == &item)};
	s.list.cursorPos[index] = pos;
}
itemDef_s *MS Match(menuDef_t *parent, int number, const char *name)
{
	s.calls[s.used++] = {4, parent == &menu, number, !std::strcmp(name, "dynamic_menu_feeder"), 0, 0};
	return &item;
}
const char *MS Translate(const char *value)
{
	int i = 0;
	while (i < 7 && value != values[i]) ++i;
	s.calls[s.used++] = {5, i, 0, 0, 0, 0};
	return i == 2 ? nullptr : "Translated string";
}
}

int UI_FeederCount(LocalClientNum_t c, UIContextIndex_t i, float id, listBoxDef_s *list) { return Count(c, i, id, list); }
int Item_ListBox_Viewmax(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *t) { return View(c, i, t); }
void Item_ListBox_SetCursorPos(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *t, int n, int v, int p) { Set(c, i, t, n, v, p); }
itemDef_s *Menu_GetMatchingItemByNumber(menuDef_t *p, int n, const char *name) { return Match(p, n, name); }
const char *UI_SafeTranslateString(const char *value) { return Translate(value); }
void I_strncpyz(char *d, const char *v, int n) { ((void (MS *)(char *, const char *, int))copy)(d, v, n); }

extern "C" void *FeederHook(int i)
{
	void *hooks[] = {(void *)Count, (void *)View, (void *)Set, (void *)Match, (void *)Translate};
	return hooks[i];
}
extern "C" int CheckFeeder(void *fn, void *strncpyz, unsigned op, unsigned seed)
{
	copy = strncpyz;
	source.parent = &menu;
	item.dataType = ITEM_TYPE_LISTBOX;
	item.typeData.textDef = &text;
	text.textTypeData.focusItemDef = &focus;
	focus.focusTypeData.listBox = &s.list;
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		auto client = next(2) ? LOCAL_CLIENT_0 : (LocalClientNum_t)-1;
		const auto index = UI_CONTEXT_0;
		const char *args[16];
		for (auto &arg : args) arg = values[next(7)];
		const char *event = values[next(7)], *onFocus = values[next(7)];
		const bool flag = next(2) != 0;
		const int argc = next(18) - 1;
		view = next(10);
		s.list.special = next(5) ? 54.f + next(2) * 0.25f : 5.f;
		s.list.rows = s.rows;
		s.list.maxRows = 8;
		s.list.rowCount = next(9);
		s.list.numColumns = next(17);
		s.list.cursorPos[0] = s.list.rowCount ? next(s.list.rowCount) : 0;
		s.list.startPos[0] = next(8);
		std::memset(s.names, 'A', sizeof(s.names));
		std::memset(s.focus, 'B', sizeof(s.focus));
		std::memset(s.text, 'C', sizeof(s.text));
		for (int row = 0; row < 8; ++row)
		{
			s.rows[row] = {s.cells[row], next(7) ? s.names[row] : nullptr, next(7) ? s.focus[row] : nullptr,
			               (bool)next(2), next(3), next(80)};
			for (int col = 0; col < 16; ++col)
			{
				char *buf = s.text[row][col];
				buf[0] = next(8) ? 0 : 'Z';
				buf[1] = 0;
				s.cells[row][col] = {next(12) - 1, next(32) + 1, next(8) ? buf : nullptr};
			}
		}
		switch (op)
		{
		case 0:
		{
			const int keys[] = {20, 21, 28, 29, 22, 154};
			int key = keys[next(6)];
			s.result = pass ? UI_OverrideKeyPress(client, index, &item, key)
			                : ((bool (MS *)(LocalClientNum_t, UIContextIndex_t, itemDef_s *, int))fn)(client, index, &item, key);
			break;
		}
		case 1:
			if (pass) UI_AddToFeeder(&source, event, argc, args);
			else ((void (MS *)(itemDef_s *, const char *, int, const char **))fn)(&source, event, argc, args);
			break;
		case 2:
			if (pass) UI_AddToFeederExtended(&source, event, onFocus, flag, argc, args);
			else ((void (MS *)(itemDef_s *, const char *, const char *, bool, int, const char **))fn)
			     (&source, event, onFocus, flag, argc, args);
			break;
		case 3:
			if (pass) UI_ClearFeeder(index, &source, flag);
			else ((void (MS *)(UIContextIndex_t, itemDef_s *, bool))fn)(index, &source, flag);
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
