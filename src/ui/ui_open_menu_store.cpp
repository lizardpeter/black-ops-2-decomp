// ui/ui_shared.cpp, Store builds: opening a menu, its focus scripts and the "play" command.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include "client/client.h"
#include "sound/snd_public_async_store.h"
#include "ui/ui_shared.h"
#include "win32/win_shared.h"

void Menu_LoseFocusDueToOpen(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu);
int Menus_RemoveFromStack(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu);
void Menu_CallOnFocusDueToOpen(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu);
void Item_RunEventScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char *eventName);
void SND_Play(const char *alias, int fadeTimeMs, float attenuation, SndEntHandle entHandle,
              const vec3_t *position, const vec3_t *direction, bool startPaused);

static_assert(offsetof(menuDef_t, priority) == 0xD0 && offsetof(menuDef_t, openSlideSpeed) == 0xE4 &&
              offsetof(menuDef_t, openFadingTime) == 0x10C && offsetof(menuDef_t, soundName) == 0x160, "open menu");
static_assert(offsetof(UiContext, isCursorVisible) == 0x18 && offsetof(UiContext, menuStack) == 0x27C0, "UiContext");

// CoDMP_X360 82682368 (1404307F0). The server inlines the same fade and play pair in Menus_SetupOpenMenu.
void UI_PlaySound(LocalClientNum_t localClientNum, const char *alias)
{
	if (g_snd_init)
	{
		if (SndCommand *cmd = SND_GetNewCommand())
		{
			cmd->type = (SndCommandType)10;  // SND_COMMAND_FADE_IN
			SND_CommandPush(cmd);
		}
	}
	const SndEntHandle ent = {((unsigned)localClientNum & 3u) << 17 | 0x80FFFu};
	SND_Play(alias, 0, 1.0f, ent, nullptr, nullptr, false);
}

// "play" at 140901710 (14041DC20)
void Script_Play(LocalClientNum_t localClientNum, UiContext *, itemDef_s *, const char **args)
{
#ifndef T6_STORE_SP
	if (Com_IsDedicatedServer())
		return;
#endif
	char alias[1024];
	if (String_Parse(args, alias, sizeof(alias)))
		UI_PlaySound(localClientNum, alias);
}

// 00731040  ui/ui_shared.cpp:7377 (140425EF0)
void Menus_SetupOpenMenu(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu)
{
	menu->window.dynamicFlags[dc->contextIndex] |= WINDOW_VISIBLE | WINDOW_HAS_FOCUS;
	Menu_CallOnFocusDueToOpen(localClientNum, dc, menu);
	if (menu->onEvent)
	{
		itemDef_s item;  // B0437: only these fields are initialized for menu scripts.
		item.parent = menu;
		item.onEvent = menu->onEvent;
		Item_RunEventScript(localClientNum, dc, &item, "onOpen");
	}
	if (dc->isCursorVisible)
		Menu_HandleMouseMove(localClientNum, dc, menu);
	if (menu->soundName)
		UI_PlaySound(localClientNum, menu->soundName);
}

// 00732740  ui/ui_shared.cpp:7272 (140425B30), including Menus_AddToStack
void Menus_Open(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu)
{
	if ((int)localClientNum != -1)
		clientUIActives[0].keyCatchers |= KEYCATCH_UI;
	for (int i = dc->openMenuCount - 1; i >= 0; --i)
		Menu_LoseFocusDueToOpen(localClientNum, dc, dc->menuStack[i].menu);

	Menus_RemoveFromStack(localClientNum, dc, menu);
	if (dc->openMenuCount == 16)
		Com_Error(ERR_DROP, "\x15Too many menus opened");
	int slot = dc->openMenuCount++;
	while (slot > 0)
	{
		const menuDef_t *other = dc->menuStack[slot - 1].menu;
		if (other && (other->priority == 1 ? 2 : other->priority) >= menu->priority)
			break;
		dc->menuStack[slot] = dc->menuStack[slot - 1];
		--slot;
	}
	dc->menuStack[slot].menu = menu;
	dc->menuStack[slot].localClientNum = localClientNum;

	if (dc->enableSlideAndFadeEffectForMenu)
	{
		const int slide = 0x20000, fade = 0x80000;
		if (menu->openSlideSpeed > 0 && (unsigned)menu->openSlideDirection < 4)
		{
			menu->window.dynamicFlags[dc->contextIndex] |= slide;
			menu->slideTimeCounter = Sys_Milliseconds();
		}
		if (menu->openFadingTime > 0)
		{
			menu->window.dynamicFlags[dc->contextIndex] |= fade;
			menu->fadeTimeCounter = Sys_Milliseconds();
		}
		if ((menu->window.dynamicFlags[dc->contextIndex] & (slide | fade)) == (slide | fade))
		{
			// B1300: the longer duration permanently replaces both menu settings.
			if (menu->openSlideSpeed < menu->openFadingTime)
				menu->openSlideSpeed = menu->openFadingTime;
			menu->openFadingTime = menu->openSlideSpeed;
		}
	}

	Menus_SetupOpenMenu(localClientNum, dc, menu);
	if (dc->openMenuCount > 0 && dc->menuStack[dc->openMenuCount - 1].menu != menu)
	{
		Menu_LoseFocusDueToOpen(localClientNum, dc, menu);
		Menus_SetupOpenMenu(localClientNum, dc, dc->menuStack[dc->openMenuCount - 1].menu);
	}
}
#endif
