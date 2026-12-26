// ui/ui_shared.cpp, Store builds. Closing a menu can leave it on the stack until its effects finish.
#define T6_SOURCE "ui/ui_shared.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include "ui/ui_shared.h"
#include "win32/win_shared.h"

void Item_RunEventScript(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item, const char *eventName);
void Item_LerpAnimationParameters(LocalClientNum_t localClientNum, UIContextIndex_t contextIndex, itemDef_s *item,
                                  float lerpValue);

static_assert(offsetof(UiContext, menuStack) == 0x27C0 && offsetof(UiContext, openMenuCount) == 0x28C0 &&
              offsetof(UiContext, enableSlideAndFadeEffectForMenu) == 0x28C4, "Store menu stack");
static_assert(offsetof(UIAnimInfo, animating) == 0x100 && offsetof(UIAnimInfo, animDuration) == 0x108,
              "Store item animation");
static_assert(offsetof(menuDef_t, fullScreen) == 0xB8 && offsetof(menuDef_t, closeSlideSpeed) == 0xE8 &&
              offsetof(menuDef_t, slideTimeCounter) == 0x118, "Store menu effects");

// 0071FC70, 1404199C0. The local client belongs to the stack entry and moves with the menu.
int Menus_RemoveFromStack(LocalClientNum_t, UiContext *dc, menuDef_t *menu)
{
	for (int i = dc->openMenuCount - 1; i >= 0; --i)
	{
		if (dc->menuStack[i].menu != menu)
			continue;
		--dc->openMenuCount;
		for (; i < dc->openMenuCount; ++i)
			dc->menuStack[i] = dc->menuStack[i + 1];
		return 1;
	}
	return 0;
}

// 007274D0, 14042E120
int Menus_AnyFullScreenVisible(UiContext *dc)
{
	for (int i = dc->openMenuCount - 1; i >= 0; --i)
	{
		const menuDef_t *menu = dc->menuStack[i].menu;
		if ((menu->window.dynamicFlags[dc->contextIndex] & WINDOW_VISIBLE) && menu->fullScreen)
			return 1;
	}
	return 0;
}

// 0072BA30, 140418FA0
void Item_UpdateAnimation(LocalClientNum_t localClientNum, UiContext *dc, itemDef_s *item)
{
	UIAnimInfo *anim = item->animInfo;
	if (!anim)
		return;
	const int now = anim->animating == 1 ? dc->realTime : Sys_Milliseconds();
	int elapsed = (int)((unsigned)now - (unsigned)anim->animStartTime);
	if (elapsed < 0)
		elapsed = anim->animDuration;
	float lerp = anim->animDuration ? (float)elapsed / (float)anim->animDuration : 1.0f;
	Item_LerpAnimationParameters(localClientNum, dc->contextIndex, item, lerp >= 1.0f ? 1.0f : lerp > 0.0f ? lerp : 0.0f);
	if (elapsed >= item->animInfo->animDuration)
	{
		item->animInfo->animating = 0;
		for (GenericEventHandler *event = item->animInfo->nextAnimState.onEvent; event; event = event->next)
		{
			if (!I_stricmp(event->name, "onEnter"))
			{
				Item_RunSingleEventScript(localClientNum, dc, item, event->eventScript);
				break;
			}
		}
	}
}

static void RunMenuEvent(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu, const char *name)
{
	if (!menu->onEvent)
		return;
	itemDef_s item;  // B0437: the menu's temporary script item has only these two fields initialized.
	item.parent = menu;
	item.onEvent = menu->onEvent;
	Item_RunEventScript(localClientNum, dc, &item, name);
}

// 0072B8C0, 140418070
void Menu_RunLeaveFocusScript(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu)
{
	RunMenuEvent(localClientNum, dc, menu, "leaveFocus");
}

// 0072C030, 140419CF0
void Menu_CallOnFocusDueToOpen(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu)
{
	if (menu->window.dynamicFlags[dc->contextIndex] & 0xA0000)
		return;
	RunMenuEvent(localClientNum, dc, menu, "onFocus");
	for (int i = 0; i < menu->itemCount; ++i)
	{
		itemDef_s *item = menu->items[i];
		const int flags = item->window.dynamicFlags[dc->contextIndex];
		if ((flags & WINDOW_VISIBLE) && (flags & WINDOW_HAS_FOCUS) && Item_IsFocusDefType(item))
		{
			Item_RunEventScript(localClientNum, dc, item, "onFocus");
			break;
		}
	}
}

static bool CloseEffectsActive(UiContext *dc, menuDef_t *menu)
{
	const int slideFlag = 0x40000, fadeFlag = 0x2000;
	int &flags = menu->window.dynamicFlags[dc->contextIndex];
	if (menu->closeSlideSpeed > 0 && (unsigned)menu->closeSlideDirection < 4 &&
	    !(flags & slideFlag) && menu->slideTimeCounter != -3)
	{
		flags |= slideFlag;
		menu->slideTimeCounter = Sys_Milliseconds();
	}
	if (menu->closeFadingTime > 0 && !(flags & fadeFlag) && menu->fadeTimeCounter != -3)
	{
		flags |= fadeFlag;
		menu->fadeTimeCounter = Sys_Milliseconds();
	}
	if (menu->slideTimeCounter == -3 || menu->fadeTimeCounter == -3)
		return false;
	if (flags & slideFlag)
	{
		if (flags & fadeFlag)
		{
			// B0438: the longer duration overwrites both settings.
			if (menu->closeSlideSpeed < menu->closeFadingTime)
				menu->closeSlideSpeed = menu->closeFadingTime;
			menu->closeFadingTime = menu->closeSlideSpeed;
		}
		if ((int)((unsigned)Sys_Milliseconds() - (unsigned)menu->slideTimeCounter) < menu->closeSlideSpeed)
			return true;
	}
	return (flags & fadeFlag) &&
	       (int)((unsigned)Sys_Milliseconds() - (unsigned)menu->fadeTimeCounter) < menu->closeFadingTime;
}

// 0072C410, 140419E30
void Menus_Close(LocalClientNum_t localClientNum, UiContext *dc, menuDef_t *menu)
{
	for (int i = dc->openMenuCount - 1; i >= 0; --i)
	{
		if (dc->menuStack[i].menu != menu)
			continue;
		for (int j = 0; j < menu->itemCount; ++j)
		{
			itemDef_s *item = menu->items[j];
			if (item->animInfo && item->animInfo->animating)
			{
				item->animInfo->animDuration = 0;
				Item_UpdateAnimation(localClientNum, dc, item);
			}
		}
		if (dc->enableSlideAndFadeEffectForMenu && CloseEffectsActive(dc, menu))
			return;
		if (menu->window.dynamicFlags[dc->contextIndex] & WINDOW_VISIBLE)
			RunMenuEvent(localClientNum, dc, menu, "onClose");
		const int flags = menu->window.dynamicFlags[dc->contextIndex];
		Menus_RemoveFromStack(localClientNum, dc, menu);
		if ((flags & WINDOW_VISIBLE) && (flags & WINDOW_HAS_FOCUS))
		{
			Menu_RunLeaveFocusScript(localClientNum, dc, menu);
			for (int j = dc->openMenuCount - 1; j >= 0; --j)
			{
				menuDef_t *next = dc->menuStack[j].menu;
				if (next->window.dynamicFlags[dc->contextIndex] & WINDOW_VISIBLE)
				{
					next->window.dynamicFlags[dc->contextIndex] |= WINDOW_HAS_FOCUS;
					Menu_CallOnFocusDueToOpen(localClientNum, dc, next);
					break;
				}
			}
		}
		break;
	}
	menu->window.dynamicFlags[dc->contextIndex] &= ~(WINDOW_HAS_FOCUS | WINDOW_VISIBLE);
}

// 0072C7A0, 14041A1D0
void Menus_CloseAll(LocalClientNum_t localClientNum, UiContext *dc)
{
	dc->enableSlideAndFadeEffectForMenu = false;
	for (int i = 0; i < dc->menuCount; ++i)
		Menus_Close(localClientNum, dc, dc->Menus[i].menu);
	dc->blurMenuStackIndex = -1;
}
#endif
