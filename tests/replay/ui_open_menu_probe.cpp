#include "client/client.h"
#include "sound/snd_public_async_store.h"
#include "ui/ui_shared.h"
#include <cstring>
#define MS __attribute__((ms_abi))

void Menus_SetupOpenMenu(LocalClientNum_t, UiContext *, menuDef_t *);
void Script_Play(LocalClientNum_t, UiContext *, itemDef_s *, const char **);
void UI_PlaySound(LocalClientNum_t, const char *);
clientUIActive_t clientUIActives[1];
int g_snd_init;

namespace
{
struct State
{
	UiContext dc;
	menuDef_t menus[16];
	SndCommand command;
	int used, catchers;
	unsigned seed, tick;
	const char *args;
	struct Call
	{
		int op, client, menu, flags, stackCount;
		unsigned handle;
	} calls[64];
};
State s, expected;
GenericEventHandler handler;
int (MS *removeMenu)(LocalClientNum_t, UiContext *, menuDef_t *);

void record(int op, int client = 0, menuDef_t *menu = nullptr, unsigned handle = 0)
{
	s.calls[s.used++] = {op, client, menu ? (int)(menu - s.menus) : -1, menu ? menu->window.dynamicFlags[0] : 0,
	                     s.dc.openMenuCount, handle};
}
unsigned MS Clock() { return ++s.tick; }
void MS Lose(LocalClientNum_t c, UiContext *, menuDef_t *menu)
{
	record(1, c, menu);
	menu->window.dynamicFlags[0] &= ~WINDOW_HAS_FOCUS;
}
void MS Focus(LocalClientNum_t c, UiContext *, menuDef_t *menu) { record(2, c, menu); }
void MS Event(LocalClientNum_t c, UiContext *dc, itemDef_s *item, const char *name)
{
	record(item->onEvent == &handler && !std::strcmp(name, "onOpen") ? 3 : -3, c, item->parent);
	if (s.seed % 13 == 0)
		dc->openMenuCount = 0;
}
int MS Mouse(LocalClientNum_t c, UiContext *, menuDef_t *menu)
{
	record(4, c, menu);
	return 0;
}
SndCommand *MS Get()
{
	record(5);
	return s.seed % 7 ? &s.command : nullptr;
}
void MS Push(SndCommand *cmd) { record(6, cmd->type); }
// SND_Play's attenuation and startPaused are constants inside the Store callee. Callers omit both.
void MS Play(const char *alias, int fade, float, SndEntHandle ent, const vec3_t *pos, const vec3_t *dir)
{
	record(!std::strcmp(alias, "ui_open") && !pos && !dir ? 7 : -7, fade, nullptr, ent.handle);
}
bool MS Dedicated()
{
	record(8);
	return s.seed % 5 == 0;
}
int MS Parse(const char **args, char *out, int len)
{
	record(9, len);
	*args += 7;
	std::strcpy(out, "ui_open");
	return s.seed % 3 != 0;
}
}

int Sys_Milliseconds() { return Clock(); }
void Menu_LoseFocusDueToOpen(LocalClientNum_t c, UiContext *dc, menuDef_t *m) { Lose(c, dc, m); }
int Menus_RemoveFromStack(LocalClientNum_t c, UiContext *dc, menuDef_t *m) { return removeMenu(c, dc, m); }
void Menu_CallOnFocusDueToOpen(LocalClientNum_t c, UiContext *dc, menuDef_t *m) { Focus(c, dc, m); }
void Item_RunEventScript(LocalClientNum_t c, UiContext *dc, itemDef_s *item, const char *name) { Event(c, dc, item, name); }
int Menu_HandleMouseMove(LocalClientNum_t c, UiContext *dc, menuDef_t *m) { return Mouse(c, dc, m); }
SndCommand *SND_GetNewCommand() { return Get(); }
void SND_CommandPush(SndCommand *cmd) { Push(cmd); }
void SND_Play(const char *alias, int fade, float attenuation, SndEntHandle ent, const vec3_t *pos, const vec3_t *dir, bool)
{
	Play(alias, fade, attenuation, ent, pos, dir);
}
bool Com_IsDedicatedServer() { return Dedicated(); }
int String_Parse(const char **args, char *out, int len) { return Parse(args, out, len); }

extern "C" void *OpenHook(int n)
{
	void *hooks[] = {(void *)Clock, (void *)Lose, (void *)Focus, (void *)Event, (void *)Mouse, (void *)Get, (void *)Push,
	                 (void *)Play, (void *)Dedicated, (void *)Parse};
	return hooks[n];
}

extern "C" int CheckOpen(void *fn, unsigned op, unsigned seed, int *catchers, int *init, void *remove)
{
	removeMenu = reinterpret_cast<decltype(removeMenu)>(remove);
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		s.seed = seed;
		unsigned state = seed;
		auto rnd = [&](int n) { state = state * 1664525u + 1013904223u; return int((state >> 8) % n); };
		*init = g_snd_init = rnd(2);
		*catchers = clientUIActives[0].keyCatchers = rnd(64);
		s.args = "ui_open more";
		s.tick = rnd(300);
		s.dc.isCursorVisible = rnd(2);
		s.dc.enableSlideAndFadeEffectForMenu = rnd(2);
		s.dc.openMenuCount = rnd(16);
		for (int i = 0; i < 16; ++i)
		{
			menuDef_t &m = s.menus[i];
			m.priority = rnd(8) - 1;
			m.window.dynamicFlags[0] = rnd(4) ? rnd(16) : 0xA0000;
			m.openSlideSpeed = rnd(50) - 3;
			m.openSlideDirection = rnd(7) - 1;
			m.openFadingTime = rnd(50) - 3;
			m.soundName = rnd(2) ? "ui_open" : nullptr;
			m.onEvent = rnd(2) ? &handler : nullptr;
			s.dc.menuStack[i] = {&m, (LocalClientNum_t)(rnd(2) - 1)};
		}
		const auto c = (LocalClientNum_t)(rnd(2) - 1);
		auto *m = &s.menus[rnd(16)];
		if (op == 0)
		{
			if (pass) UI_PlaySound(c, "ui_open");
			else ((void (MS *)(LocalClientNum_t, const char *))fn)(c, "ui_open");
		}
		else if (op == 1)
		{
			if (pass) Script_Play(c, &s.dc, nullptr, &s.args);
			else ((void (MS *)(LocalClientNum_t, UiContext *, itemDef_s *, const char **))fn)(c, &s.dc, nullptr, &s.args);
		}
		else if (!pass)
			((void (MS *)(LocalClientNum_t, UiContext *, menuDef_t *))fn)(c, &s.dc, m);
		else if (op == 2)
			Menus_SetupOpenMenu(c, &s.dc, m);
		else
			Menus_Open(c, &s.dc, m);
		s.catchers = pass ? clientUIActives[0].keyCatchers : *catchers;
		if (!pass)
			std::memcpy(&expected, &s, sizeof(s));
	}
	return std::memcmp(&s, &expected, sizeof(s));
}
