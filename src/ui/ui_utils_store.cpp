// ui/ui_utils.cpp, Store builds: menu geometry, text editing and the menu string pool.
#define T6_SOURCE "ui/ui_utils.cpp"
#ifdef T6_STORE
#include <ctype.h>
#include <string.h>
#include "t6_static.h"
#include "universal/q_shared.h"
#include "universal/q_parse_store.h"
#include "ui/ui_shared.h"
#include "win32/win_shared.h"

static_assert(offsetof(textDef_s, textTypeData) == 0x90 && offsetof(focusItemDef_s, focusTypeData) == 0x28 &&
              offsetof(editFieldDef_s, cursorPos) == 0, "edit field cursor");
static_assert(offsetof(menuDef_t, itemCount) == 0xC0 && offsetof(windowDef_t, rectClient) == 0x20 &&
              offsetof(windowDef_t, border) == 0x41 && offsetof(windowDef_t, borderSize) == 0x54, "menu borders");

// 0073CE50  ui/ui_utils.cpp:278 (14043A150)
int Item_GetCursorPosOffset(UIContextIndex_t contextIndex, itemDef_s *item, const char *text, int delta)
{
	int pos = Item_GetEditFieldDef(item)->cursorPos[contextIndex];
	const auto color = [](const char *s) { return s[0] == '^' && s[1] >= '0' && s[1] <= '9'; };
	if (delta > 0)
	{
		// Forward motion also skips colour codes immediately after the last visible character.
		for (;;)
		{
			while (color(text + pos))
				pos += 2;
			if (!text[pos] || !delta)
				break;
			++pos;
			--delta;
		}
	}
	else
	{
		while (pos && delta)
		{
			if (pos >= 2 && color(text + pos - 2))
				pos -= 2;
			else
			{
				--pos;
				++delta;
			}
		}
	}
	return pos;
}

// 0073D140  ui/ui_utils.cpp:376 (14043A2E0), with Item_SetScreenCoords inlined
void Menu_UpdatePosition(UIContextIndex_t contextIndex, menuDef_t *menu)
{
	if (!menu)
		return;
	const windowDef_t &parent = menu->window;
	float x = parent.rect.x;
	float y = parent.rect.y;
	if (parent.border)
	{
		x += parent.borderSize;
		y += parent.borderSize;
	}
	for (int i = 0; i < menu->itemCount; ++i)
	{
		itemDef_s *item = menu->items[i];
		if (!item)
			continue;
		windowDef_t &window = item->window;
		rectDef_s &rect = window.rect;
		rect = window.rectClient;
		rect.x += window.border ? x + window.borderSize : x;
		rect.y += window.border ? y + window.borderSize : y;
		if (!rect.horzAlign && !rect.vertAlign)
		{
			rect.horzAlign = parent.rect.horzAlign;
			rect.vertAlign = parent.rect.vertAlign;
		}
		if (textDef_s *text = Item_GetTextDef(item))
		{
			rectDef_s &bounds = text->textRect[contextIndex];
			bounds.w = bounds.h = 0.0f;
			bounds.horzAlign = bounds.vertAlign = 0;
		}
	}
}

T6_STATIC stringDef_s *g_strHandle[2048] T6_AT("", "g_strHandle");

// 0073C510  ui/ui_utils.cpp:660 (14043A560)
const char *String_Alloc(const char *p)
{
	if (!p)
		return nullptr;
	if (!*p)
		return "";

	unsigned hash = 0;
	unsigned weight = 119;
	for (const char *s = p; *s; ++s)
		hash += tolower(*s) * weight++;
	stringDef_s *&head = g_strHandle[hash & 2047];
	for (stringDef_s *entry = head; entry; entry = entry->next)
		if (!strcmp(entry->str, p))
			return entry->str;

	char *copy = static_cast<char *>(Hunk_AllocAlign((int)strlen(p) + 1, 1));
	strcpy(copy, p);
	// B0914: on a collision the loop remembers the predecessor, not the tail, of a multi-node chain.
	stringDef_s *previous = head;
	for (stringDef_s *entry = head; entry && entry->next; entry = entry->next)
		previous = entry;
	auto *entry = static_cast<stringDef_s *>(Hunk_AllocAlign(sizeof(stringDef_s), 4));
	entry->next = nullptr;
	entry->str = copy;
	if (previous)
		previous->next = entry;
	else
		head = entry;
	return copy;
}

// 0073CB80  ui/ui_utils.cpp:972 (14043ADE0)
char *UI_GetBusyDotsIndicator()
{
	switch ((Sys_Milliseconds() / 500) & 3)
	{
	case 1: return const_cast<char *>(".  ");
	case 2: return const_cast<char *>(".. ");
	case 3: return const_cast<char *>("...");
	default: return const_cast<char *>("   ");
	}
}

// CoDMP_X360 8268E380 (14043A6D0)
int Int_Parse(const char **text, int *value)
{
	const char *token = Com_ParseOnLine(text);
	if (!token || !*token)
		return 0;
	// B1358: atoi accepts an invalid token as zero or a numeric prefix as the whole value.
	*value = atoi(token);
	return 1;
}
#endif
