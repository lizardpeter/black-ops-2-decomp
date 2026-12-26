// Feed identical UI states to both functions, including already populated hash chains.
#include "universal/dvar.h"
#include "ui/ui_shared.h"
#include <cctype>
#include <cstring>

#define MS __attribute__((ms_abi))
void LerpColor(const vec4_t &, const vec4_t &, vec4_t &, float);
void UI_FilterStringForButtonAnimation(char *, unsigned);

stringDef_s *g_strHandle[2048];
const dvar_t *loc_language;

namespace
{
unsigned tick;
unsigned MS Clock() { return tick; }
int MS Lower(int c) { return std::tolower(c); }

struct Pool
{
	alignas(8) char data[1024];
	int used, count;
	struct Allocation { int size, align; } calls[32];
	const char *results[16];
} pool;

void *MS Allocate(int size, int align)
{
	pool.calls[pool.count++] = {size, align};
	int offset = (pool.used + 7) & ~7;
	pool.used = offset + size;
	return pool.data + offset;
}

struct Layout
{
	menuDef_t menu;
	itemDef_s items[8];
	textDef_s texts[8];
	itemDef_s *pointers[8];
};

struct Rng
{
	unsigned value;
	unsigned operator()(unsigned n)
	{
		value = 1664525u * value + 1013904223u;
		return (value >> 8) % n;
	}
	float number() { return (int((*this)(20001)) - 10000) / 317.0f; }
	rectDef_s rect() { return {number(), number(), number(), number(), int((*this)(3)), int((*this)(3))}; }
};

bool Cursor(void *fn, unsigned seed)
{
	const char *texts[] = {"", "^2", "a^1^2b^3", "^^^9a^^z", "^X ^5xyz", "plain", "^0^1^2", "^"};
	const char *text = texts[seed % 8];
	const int kinds[] = {5, 7, 8, 9, 12, 13, 14, 16, 30};
	itemDef_s item{};
	textDef_s def{};
	focusItemDef_s focus{};
	editFieldDef_s edit{};
	item.dataType = kinds[(seed / 8) % 9];
	item.typeData.textDef = &def;
	def.textTypeData.focusItemDef = &focus;
	focus.focusTypeData.editField = &edit;
	edit.cursorPos[0] = (seed / 8) % (std::strlen(text) + 1);
	const int delta = (int)((seed / 128) % 25) - 12;
	auto original = (int (MS *)(UIContextIndex_t, itemDef_s *, const char *, int))fn;
	return original(UIContextIndex_t(0), &item, text, delta)
	       == Item_GetCursorPosOffset(UIContextIndex_t(0), &item, text, delta);
}

bool Position(void *fn, unsigned seed)
{
	Layout l{};
	Rng rnd{seed};
	l.menu.window.rect = rnd.rect();
	l.menu.window.border = rnd(2);
	l.menu.window.borderSize = rnd.number();
	l.menu.items = l.pointers;
	l.menu.itemCount = rnd(9);
	for (int i = 0; i < 8; ++i)
	{
		l.pointers[i] = rnd(8) ? &l.items[i] : nullptr;
		l.items[i].window.rectClient = rnd.rect();
		l.items[i].window.borderSize = rnd.number();
		l.items[i].window.border = rnd(2);
		l.items[i].dataType = rnd(32);
		l.items[i].typeData.textDef = rnd(4) ? &l.texts[i] : nullptr;
		l.texts[i].textRect[0] = rnd.rect();
	}
	auto *menu = seed % 29 ? &l.menu : nullptr;
	Layout before = l;
	((void (MS *)(UIContextIndex_t, menuDef_t *))fn)(UIContextIndex_t(0), menu);
	Layout expected = l;
	l = before;
	Menu_UpdatePosition(UIContextIndex_t(0), menu);
	return !std::memcmp(&l, &expected, sizeof(l));
}

bool Strings(void *fn, unsigned seed, stringDef_s **table)
{
	// Case variants have the same hash but compare differently. Re-request earlier entries after collisions.
	const char *words[] = {"menu", "MENU", "Menu", "mEnU", "menu", "MENU", "a", "menu0", "menu1"};
	stringDef_s *expect[2048];
	Pool expected{};
	for (int pass = 0; pass < 2; ++pass)
	{
		auto **buckets = pass ? g_strHandle : table;
		std::memset(buckets, 0, sizeof(g_strHandle));
		pool = {};
		Rng rnd{seed};
		for (int i = 0; i < 16; ++i)
		{
			const char *s = i == 0 ? nullptr : i == 1 ? "" : words[i < 8 ? i - 2 : rnd(9)];
			const char *out = pass ? String_Alloc(s) : ((const char *(MS *)(const char *))fn)(s);
			if (s ? !out || std::strcmp(out, s) : out != nullptr)
				return false;
			if (s && *s)
				pool.results[i] = out;
		}
		if (!pass)
		{
			expected = pool;
			std::memcpy(expect, buckets, sizeof(expect));
		}
	}
	return !std::memcmp(&pool, &expected, sizeof(pool)) && !std::memcmp(expect, g_strHandle, sizeof(expect));
}

bool Colors(void *fn, unsigned seed)
{
	Rng rnd{seed};
	vec4_t v[3]{};
	for (auto &color : v)
		for (float &channel : color.v)
			channel = rnd.number() * 0.05f;
	const float t = (seed % 41) * 0.03125f;
	const int out = seed % 3;
	vec4_t reference[3];
	std::memcpy(reference, v, sizeof(v));
	((void (MS *)(const vec4_t &, const vec4_t &, vec4_t &, float))fn)(reference[0], reference[1], reference[out], t);
	LerpColor(v[0], v[1], v[out], t);
	return !std::memcmp(reference, v, sizeof(v));
}

bool Buttons(void *fn, unsigned seed, const dvar_t **language)
{
	static dvar_t dvar;
	dvar.type = DVAR_TYPE_INT;
	dvar.current.integer = seed % 3 ? 1 : 10;
	*language = loc_language = seed % 7 ? &dvar : nullptr;
	char str[] = "\x10" "Go\x11\x10!\xbc\xbd\0\x10";
	char reference[sizeof(str)];
	std::memcpy(reference, str, sizeof(str));
	unsigned size = seed % (sizeof(str) + 1);
	((void (MS *)(char *, unsigned))fn)(reference, size);
	UI_FilterStringForButtonAnimation(str, size);
	return !std::memcmp(reference, str, sizeof(str));
}
}

int Sys_Milliseconds() { return (int)tick; }
int Dvar_GetInt(const dvar_t *dvar) { return dvar ? dvar->current.integer : 0; }
void *Hunk_AllocAlign(int size, int align) { return Allocate(size, align); }

extern "C" void *UiUtilsHook(int i)
{
	if (!i) return reinterpret_cast<void *>(Clock);
	if (i == 1) return reinterpret_cast<void *>(Lower);
	return reinterpret_cast<void *>(Allocate);
}

extern "C" int UiUtilsCheck(void *fn, int op, unsigned seed, stringDef_s **table, const dvar_t **language)
{
	tick = seed % 11 ? seed : 0u - seed;
	switch (op)
	{
	case 0: return Cursor(fn, seed);
	case 1: return Position(fn, seed);
	case 2: return Strings(fn, seed, table);
	case 3: return !std::strcmp(((char *(MS *)())fn)(), UI_GetBusyDotsIndicator());
	case 4: return Colors(fn, seed);
	case 5: return Buttons(fn, seed, language);
	default: return 0;
	}
}
