// Compare the stack, effects, animation state, script arguments and exact interpolation values.
#include "universal/q_shared.h"
#include "ui/ui_shared.h"

#include <cstring>
#include <strings.h>

#define MS __attribute__((ms_abi))
int Menus_RemoveFromStack(LocalClientNum_t, UiContext *, menuDef_t *);
int Menus_AnyFullScreenVisible(UiContext *);
void Item_UpdateAnimation(LocalClientNum_t, UiContext *, itemDef_s *);
void Menu_RunLeaveFocusScript(LocalClientNum_t, UiContext *, menuDef_t *);
void Menu_CallOnFocusDueToOpen(LocalClientNum_t, UiContext *, menuDef_t *);
void Menus_CloseAll(LocalClientNum_t, UiContext *);

namespace
{
struct State
{
	UiContext dc;
	menuDef_t menus[8];
	itemDef_s items[16];
	UIAnimInfo anims[16];
	int result;
	unsigned clock, used;
	struct Call { int menu, item, script; float fraction; } calls[128];
};
State s, expected;
itemDef_s *items[16];
GenericEventScript scripts[4];
GenericEventHandler events[] = {{"onClose", scripts, events + 1}, {"ONFOCUS", scripts + 1, events + 2},
                                {"leaveFocus", scripts + 2, events + 3}, {"onEnter", scripts + 3, nullptr}};
unsigned MS Clock() { return ++s.clock; }
void MS Lerp(LocalClientNum_t, UIContextIndex_t, itemDef_s *item, float fraction)
{
	s.calls[s.used++] = {-1, (int)(item - s.items), -1, fraction};
}
void MS Script(LocalClientNum_t client, UiContext *dc, itemDef_s *item, GenericEventScript *script)
{
	int slot = -1;
	for (int i = 0; i < 16; ++i)
		if (items[i] == item)
			slot = i;
	s.calls[s.used++] = {(int)(item->parent - s.menus), slot, (int)(script - scripts), 0};
	if (script == scripts && dc->realTime % 5 == 1)
		item->parent->window.dynamicFlags[0] &= ~WINDOW_HAS_FOCUS;
}
}

static void (MS *runEvent)(LocalClientNum_t, UiContext *, itemDef_s *, const char *);
void Item_RunEventScript(LocalClientNum_t client, UiContext *dc, itemDef_s *item, const char *name)
{
	runEvent(client, dc, item, name);
}

int Sys_Milliseconds() { return Clock(); }
int I_stricmp(const char *a, const char *b) { return strcasecmp(a, b); }
void Item_LerpAnimationParameters(LocalClientNum_t client, UIContextIndex_t index, itemDef_s *item, float fraction)
{
	Lerp(client, index, item, fraction);
}
void Item_RunSingleEventScript(LocalClientNum_t client, UiContext *dc, itemDef_s *item, GenericEventScript *script)
{
	Script(client, dc, item, script);
}

extern "C" void *MenuHook(int i) { return i == 0 ? (void *)Clock : i == 1 ? (void *)Lerp : (void *)Script; }

extern "C" int RunMenu(unsigned char *base, unsigned eventRva, unsigned targetRva, unsigned op, unsigned seed)
{
	runEvent = reinterpret_cast<decltype(runEvent)>(base + eventRva);
	for (int pass = 0; pass < 2; ++pass)
	{
		unsigned state = seed;
		auto next = [&]() { state = state * 1664525u + 1013904223u; return state >> 8; };
		std::memset(&s, 0, sizeof(s));
		UiContext *dc = &s.dc;
		dc->realTime = next() % 100;
		dc->menuCount = next() % 9;
		dc->openMenuCount = next() % 17;
		dc->enableSlideAndFadeEffectForMenu = next() % 2;
		dc->blurMenuStackIndex = next() % 8;
		s.clock = next() % 100;
		for (int i = 0; i < 16; ++i)
		{
			dc->menuStack[i].menu = &s.menus[next() % 8];
			dc->menuStack[i].localClientNum = next() % 2 ? LOCAL_CLIENT_0 : (LocalClientNum_t)-1;
			itemDef_s *item = items[i] = &s.items[i];
			item->parent = &s.menus[i / 2];
			item->onEvent = &events[next() % 4];
			item->window.dynamicFlags[0] = next() % 8;
			item->dataType = next() % 32;
			UIAnimInfo &anim = s.anims[i];
			item->animInfo = next() % 4 ? &anim : nullptr;
			anim.animating = next() % 3;
			anim.animStartTime = next() % 60;
			anim.animDuration = next() % 80;
			anim.nextAnimState.onEvent = next() % 2 ? events : nullptr;
		}
		for (int i = 0; i < 8; ++i)
		{
			menuDef_t &m = s.menus[i];
			dc->Menus[i].menu = &m;
			m.window.dynamicFlags[0] = next() & (next() % 2 ? 0xE2006 : 6);
			m.fullScreen = next() % 3 == 0;
			m.closeSlideSpeed = next() % 20;
			m.closeSlideDirection = (int)(next() % 7) - 1;
			m.closeFadingTime = next() % 20;
			m.slideTimeCounter = next() % 8 ? (int)(next() % 60) : -3;
			m.fadeTimeCounter = next() % 8 ? (int)(next() % 60) : -3;
			m.onEvent = next() % 4 ? events : nullptr;
			m.itemCount = next() % 3;
			m.items = &items[2 * i];
		}
		menuDef_t *m = &s.menus[next() % 8];
		const auto c = LOCAL_CLIENT_0;
		if (!pass)
		{
			using Menu = void(MS *)(LocalClientNum_t, UiContext *, menuDef_t *);
			switch (op)
			{
			case 0: s.result = ((int(MS *)(LocalClientNum_t, UiContext *, menuDef_t *))(base + targetRva))(c, dc, m); break;
			case 1: s.result = ((int(MS *)(UiContext *))(base + targetRva))(dc); break;
			case 2: ((void(MS *)(LocalClientNum_t, UiContext *, itemDef_s *))(base + targetRva))(c, dc, *m->items); break;
			case 3: ((Menu)(base + targetRva))(c, dc, m); break;
			case 4: ((Menu)(base + targetRva))(c, dc, m); break;
			case 5: ((Menu)(base + targetRva))(c, dc, m); break;
			case 6: ((void(MS *)(LocalClientNum_t, UiContext *))(base + targetRva))(c, dc); break;
			}
			std::memcpy(&expected, &s, sizeof(s));
		}
		else
		{
			switch (op)
			{
			case 0: s.result = Menus_RemoveFromStack(c, dc, m); break;
			case 1: s.result = Menus_AnyFullScreenVisible(dc); break;
			case 2: Item_UpdateAnimation(c, dc, *m->items); break;
			case 3: Menu_RunLeaveFocusScript(c, dc, m); break;
			case 4: Menu_CallOnFocusDueToOpen(c, dc, m); break;
			case 5: Menus_Close(c, dc, m); break;
			case 6: Menus_CloseAll(c, dc); break;
			}
		}
	}
	return std::memcmp(&s, &expected, sizeof(s));
}
