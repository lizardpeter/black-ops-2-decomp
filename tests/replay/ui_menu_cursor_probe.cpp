#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "ui/ui_shared.h"
#include "ui/ui_register_dvars.h"
#include <cstring>
#include <cstdlib>

#define MS __attribute__((ms_abi))
itemDef_s *Menu_SetPrevCursorItem(LocalClientNum_t, UiContext *, menuDef_t *);
itemDef_s *Menu_SetNextCursorItem(LocalClientNum_t, UiContext *, menuDef_t *, int);

namespace
{
struct State
{
	UiContext dc;
	menuDef_t menu;
	itemDef_s items[16];
	itemDef_s *slots[17];
	textDef_s texts[16];
	focusItemDef_s focuses[16];
	editFieldDef_s edits[16];
	dvar_t ignore, previous;
	int hits[16], used;
	struct Call
	{
		int op, client, slot, cursor, previous;
		float x, y;
	} calls[80];
	itemDef_s *result;
};
State s, expected;

int MS Focus(LocalClientNum_t client, UiContext *dc, itemDef_s *item, float x, float y)
{
	int slot = int(item - s.items);
	if (dc != &s.dc || s.used >= 80)
		std::abort();
	s.calls[s.used++] = {1, client, slot, s.menu.cursorItem[0], s.previous.current.integer, x, y};
	return s.hits[slot];
}
void MS Set(const dvar_t *dvar, int value, DvarSetSource source)
{
	if (dvar != &s.previous || s.used >= 80)
		std::abort();
	s.calls[s.used++] = {2, source, value, s.menu.cursorItem[0], s.previous.current.integer, 0, 0};
	s.previous.current.integer = value;
}
}

const dvar_t *ui_prevTextEntryBox = &s.previous;
const dvar_t *ui_ignoreMousePos = &s.ignore;

int Item_SetFocus(LocalClientNum_t client, UiContext *dc, itemDef_s *item, float x, float y)
{
	return Focus(client, dc, item, x, y);
}
void Dvar_SetIntFromSource(const dvar_t *dvar, int value, DvarSetSource source)
{
	Set(dvar, value, source);
}
extern "C" void *CursorHook(int i)
{
	void *hooks[] = {(void *)Focus, (void *)Set, &s.ignore, &s.previous};
	return hooks[i];
}
extern "C" int CheckCursor(void *original, unsigned op, unsigned seed)
{
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		auto client = next(2) ? LOCAL_CLIENT_0 : (LocalClientNum_t)-1;
		const int usedTab = next(2);
		s.dc.cursor = {next(400) / 3.f, next(600) / 7.f};
		s.ignore.type = DVAR_TYPE_BOOL;
		s.ignore.current.enabled = next(2);
		s.previous.type = DVAR_TYPE_INT;
		// Back items[-1] with a sentinel for an empty focus search (B1318).
		s.menu.items = s.slots + 1;
		s.slots[0] = s.items + 15;
		const bool tab = usedTab && s.ignore.current.enabled;
		s.menu.itemCount = tab ? next(15) + 2 : next(17);
		s.menu.cursorItem[0] = next(s.menu.itemCount + 2) - 1;
		s.previous.current.integer = next(3) ? next(s.menu.itemCount + 1) : -1;
		for (int i = 0; i < 16; ++i)
		{
			s.menu.items[i] = s.items + i;
			itemDef_s &item = s.items[i];
			item.window.rect.x = next(512) / 9.f;
			item.window.rect.y = next(384) / 5.f;
			item.dataType = next(34);
			item.typeData.textDef = s.texts + i;
			s.texts[i].textTypeData.focusItemDef = s.focuses + i;
			s.focuses[i].focusTypeData.editField = next(4) ? s.edits + i : nullptr;
			s.edits[i].maxCharsGotoNext = next(4);
			s.hits[i] = !next(4);
		}
		if (tab)
		{
			// Provide a reachable tab target, even on wrap (B1317).
			s.items[1].dataType = 5;
			s.focuses[1].focusTypeData.editField = s.edits + 1;
			s.edits[1].maxCharsGotoNext = 1;
			s.hits[1] = 1;
		}
		if (!op)
			s.result = pass ? Menu_SetPrevCursorItem(client, &s.dc, &s.menu)
			                : ((itemDef_s *(MS *)(LocalClientNum_t, UiContext *, menuDef_t *))original)(client, &s.dc, &s.menu);
		else
			s.result = pass ? Menu_SetNextCursorItem(client, &s.dc, &s.menu, usedTab)
			                : ((itemDef_s *(MS *)(LocalClientNum_t, UiContext *, menuDef_t *, int))original)(
			                      client, &s.dc, &s.menu, usedTab);
		if (!pass)
			std::memcpy(&expected, &s, sizeof(s));
	}
	return std::memcmp(&s, &expected, sizeof(s));
}
