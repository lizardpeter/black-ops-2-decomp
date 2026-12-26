#include "client/client.h"
#include "sound/snd_public_async_store.h"
#include "ui/ui_shared.h"
#include <asm/prctl.h>
#include <cstdlib>
#include <cstring>
#include <sys/syscall.h>
#include <unistd.h>
#define MS __attribute__((ms_abi))
void UI_MoveFeeder_f();
void UI_AddToFeeder_f();
void UI_AddToFeederExtended_f();
void UI_ClearFeeder_f();
void UI_ClearFeederWithoutResetCursor_f();
void UI_RaiseFeederEvent_f();
void UI_ChangeRowStatus_f();
void UI_PlaySound_f();
ClientGameState clientGameStates[MAX_LOCAL_CLIENTS];
int g_snd_init;

namespace
{
struct State
{
	int used;
	struct Call { int kind, a, b, c, d; } calls[24];
	MenuRow rows[12];
	listBoxDef_s list;
};
State s, expected;
menuDef_t menu;
itemDef_s items[2];
focusItemDef_s focus;
textDef_s text;
SndCommand command;
int count, view;
bool found, canPlay;
CmdArgs args;
alignas(16) unsigned char teb[256], tls[256];
void *slots[] = {tls};
void *values[16];
unsigned long oldGS;
void *compare;
ClientGameState *states;
int *snd;

void Log(int op, int a = 0, int b = 0, int c = 0, int d = 0) { s.calls[s.used++] = {op, a, b, c, d}; }
int Arg(const char *p)
{
	if (!*p) return -1;
	for (int i = 0; i < args.argc[args.nesting]; ++i)
		if (p == args.argv[args.nesting][i]) return i;
	return -2;
}
itemDef_s *MS Find(menuDef_t *m, const char *name)
{
	Log(1, m == &menu, Arg(name));
	return found ? &items[1] : nullptr;
}
int MS Count(LocalClientNum_t c, UIContextIndex_t, float id, listBoxDef_s *list)
{
	Log(2, c, (int)id, list == &s.list);
	return count;
}
int MS View(LocalClientNum_t c, UIContextIndex_t, itemDef_s *item)
{
	Log(3, c, (int)(item - items));
	return view;
}
void MS Set(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item, int max, int visible, int pos)
{
	Log(4, client, index, (int)(item - items));
	Log(5, max, visible, pos);
}
void MS Select(LocalClientNum_t, UIContextIndex_t, float id, int pos) { Log(6, (int)id, pos); }
void MS Add(itemDef_s *item, const char *event, int argc, const char *argv[])
{
	Log(7, item == items, Arg(event), argc);
	for (int i = 0; i < argc; ++i)
		Log(8, Arg(argv[i]));
}
void MS Extended(itemDef_s *item, const char *event, const char *onFocus, bool disabled, int argc, const char *argv[])
{
	Log(9, Arg(onFocus), disabled);
	Add(item, event, argc, argv);
}
void MS Clear(UIContextIndex_t index, itemDef_s *item, bool reset) { Log(10, index, item == items, reset); }
void MS Raise(LocalClientNum_t c, itemDef_s *item, const char *event) { Log(11, c, item == items, Arg(event)); }
itemDef_s *MS Match(menuDef_t *m, int n, const char *name)
{
	Log(12, m == &menu, n, !std::strcmp(name, "dynamic_menu_feeder"));
	return &items[1];
}
SndCommand *MS Get() { Log(13); return canPlay ? &command : nullptr; }
void MS Push(SndCommand *cmd) { Log(14, cmd == &command, cmd->type); }
void MS Play(const char *alias, int fade, float, SndEntHandle ent, const vec3_t *pos, const vec3_t *dir)
{
	Log(15, Arg(alias), fade, ent.handle, !pos && !dir);
}
int MS Atoi(const char *str) { return std::atoi(str); }
}

void *Sys_GetValue(int i) { return values[i]; }
int I_stricmp(const char *a, const char *b) { return ((int (MS *)(const char *, const char *))compare)(a, b); }
itemDef_s *Menu_FindItemByName(menuDef_t *m, const char *name) { return Find(m, name); }
int UI_FeederCount(LocalClientNum_t c, UIContextIndex_t i, float id, listBoxDef_s *l) { return Count(c, i, id, l); }
int Item_ListBox_Viewmax(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *item) { return View(c, i, item); }
void Item_ListBox_SetCursorPos(LocalClientNum_t c, UIContextIndex_t i, itemDef_s *t, int m, int v, int p) { Set(c, i, t, m, v, p); }
void UI_FeederSelection(LocalClientNum_t c, UIContextIndex_t i, float id, int pos) { Select(c, i, id, pos); }
void UI_AddToFeeder(itemDef_s *t, const char *e, int n, const char *a[]) { Add(t, e, n, a); }
void UI_AddToFeederExtended(itemDef_s *t, const char *e, const char *f, bool d, int n, const char *a[]) { Extended(t, e, f, d, n, a); }
void UI_ClearFeeder(UIContextIndex_t i, itemDef_s *item, bool reset) { Clear(i, item, reset); }
void UI_RaiseFeederEvent(LocalClientNum_t c, itemDef_s *t, const char *event) { Raise(c, t, event); }
itemDef_s *Menu_GetMatchingItemByNumber(menuDef_t *m, int n, const char *name) { return Match(m, n, name); }
SndCommand *SND_GetNewCommand() { return Get(); }
void SND_CommandPush(SndCommand *cmd) { Push(cmd); }
void SND_Play(const char *a, int f, float v, SndEntHandle ent, const vec3_t *p, const vec3_t *d, bool) { Play(a, f, v, ent, p, d); }

extern "C" void *CommandHook(int i)
{
	void *hooks[] = {(void *)Find, (void *)Count, (void *)View, (void *)Set, (void *)Select, (void *)Add,
	                 (void *)Extended, (void *)Clear, (void *)Raise, (void *)Match, (void *)Get, (void *)Push,
	                 (void *)Play, (void *)Atoi};
	return hooks[i];
}
extern "C" int CommandStart(unsigned offset, ClientGameState *original, int *init, void *icmp)
{
	compare = icmp;
	states = original;
	snd = init;
	values[4] = &args;
	*reinterpret_cast<void ***>(teb + 0x58) = slots;
	*reinterpret_cast<void ***>(tls + offset) = values;
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &oldGS)) return -1;
	return (int)syscall(SYS_arch_prctl, ARCH_SET_GS, teb);
}
extern "C" int CommandEnd() { return (int)syscall(SYS_arch_prctl, ARCH_SET_GS, oldGS); }

extern "C" int CheckCommand(void *fn, unsigned op, unsigned seed)
{
	void (*handlers[])() = {UI_MoveFeeder_f, UI_AddToFeeder_f, UI_AddToFeederExtended_f, UI_ClearFeeder_f,
	                       UI_ClearFeederWithoutResetCursor_f, UI_RaiseFeederEvent_f, UI_ChangeRowStatus_f, UI_PlaySound_f};
	for (int pass = 0; pass < 2; ++pass)
	{
		s = {};
		unsigned rng = seed;
		auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
		int n = args.nesting = next(8);
		const char *commands[] = {"top", "TOP", "bottom", "BoTTom", "4", "18", "-55", "999", "0", "name"};
		const char *argv[] = {"cmd", commands[next(10)], next(2) ? "3" : "1", next(2) ? "-1" : "0",
		                      "a", "b", "c", "d", "e", "f", "g", "h", "i", "j"};
		args.argv[n] = argv;
		args.argc[n] = next(op == 1 ? 13 : op == 2 ? 15 : 6);
		args.itemDef[n] = op == 0 && !next(8) ? nullptr : items;
		states[0].localClientNum = clientGameStates[0].localClientNum = LOCAL_CLIENT_0;
		states[0].uiContextIndex = clientGameStates[0].uiContextIndex = UI_CONTEXT_0;
		*snd = g_snd_init = next(2);
		canPlay = next(2);
		command.type = (SndCommandType)0;
		found = next(4) != 0;
		count = next(35);
		view = next(15);
		for (auto &item : items)
		{
			item.parent = &menu;
			item.dataType = op == 0 && !next(5) ? 0 : ITEM_TYPE_LISTBOX;
			item.typeData.textDef = &text;
		}
		text.textTypeData.focusItemDef = &focus;
		focus.focusTypeData.listBox = op == 0 && !next(7) ? nullptr : &s.list;
		s.list.rows = s.rows;
		s.list.rowCount = next(13);
		s.list.cursorPos[0] = next(25);
		s.list.startPos[0] = next(18);
		s.list.notselectable = next(2);
		s.list.special = (float)next(80);
		for (MenuRow &row : s.rows)
		{
			row.name = next(6);
			row.status = next(3);
		}
		if (!pass) ((void (MS *)())fn)();
		else handlers[op]();
		if (!pass) expected = s;
	}
	return std::memcmp(&s, &expected, sizeof(s)) != 0;
}
