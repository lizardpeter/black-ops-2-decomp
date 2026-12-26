#include "bgame/bg_unlockables_store.h"
#include "ui/ui_emblem.h"
#include <asm/prctl.h>
#include <cstdarg>
#include <cstdlib>
#include <sys/syscall.h>
#include <unistd.h>
#define MS __attribute__((ms_abi))

const char *UI_EmblemGetLayerName(int);
int UI_EmblemGetFilterCount(ControllerIndex_t, int, int);
short UI_EmblemGetFilterIconID(ControllerIndex_t, int, int, int);
void UI_EmblemSetClanIdentity_f();

EmblemSet emblemSet;
EmblemSet *s_emblemSet = &emblemSet;
CompositeEmblemLayer s_emblem[MAX_EMBLEM_LAYERS];
extern const EmblemFilterState s_filterStates[4] = {
	{"MENU_EMBLEM_ALL", 0, 0}, {"MENU_EMBLEM_UNLOCKED", 0, 1},
	{"MENU_EMBLEM_PURCHASED", 2, 0}, {"MENU_EMBLEM_AFFORDABLE", 4, 1}};

namespace
{
struct State
{
	int controller, include, exclude, fetched, result, formatted;
	const char *description;
	uint64_t fileID;
};
State s, expected;
ResultCache results;
CmdArgs args;
alignas(16) unsigned char teb[256], tls[256];
void *slots[] = {tls};
void *values[16];
unsigned long oldGS;
char label[] = "formatted";

char *MS Format(const char *format, const char *value)
{
	if (std::strcmp(format, "%s"))
		std::abort();
	s.formatted++;
	s.description = value;
	return label;
}
ResultCache *MS Results(ControllerIndex_t controller, unsigned short include, unsigned short exclude)
{
	s.controller = controller;
	s.include = include;
	s.exclude = exclude;
	return &results;
}
unsigned char *MS Pool(uint64_t id)
{
	++s.fetched;
	s.fileID = id;
	return (unsigned char *)s_emblem;
}
__int64 MS Atoi64(const char *str) { return std::atoll(str); }
}

char *va(const char *format, ...)
{
	va_list ap;
	va_start(ap, format);
	const char *value = va_arg(ap, const char *);
	va_end(ap);
	return Format(format, value);
}
ResultCache *BG_EmblemsGetResults(ControllerIndex_t controller, unsigned short include, unsigned short exclude)
{
	return Results(controller, include, exclude);
}
unsigned char *UI_EmblemPool_Get(uint64_t id) { return Pool(id); }
__int64 I_atoi64(const char *str) { return Atoi64(str); }
void *Sys_GetValue(int i) { return values[i]; }

extern "C" void *EmblemHook(int i)
{
	void *hooks[] = {(void *)Format, (void *)Results, (void *)Pool, (void *)Atoi64, &emblemSet};
	return hooks[i];
}
extern "C" int EmblemStart()
{
	values[4] = &args;
	*reinterpret_cast<void ***>(teb + 0x58) = slots;
	*reinterpret_cast<void ***>(tls + 0xB0) = values;
	if (syscall(SYS_arch_prctl, ARCH_GET_GS, &oldGS)) return -1;
	return (int)syscall(SYS_arch_prctl, ARCH_SET_GS, teb);
}
extern "C" int EmblemEnd() { return (int)syscall(SYS_arch_prctl, ARCH_SET_GS, oldGS); }

extern "C" int CheckEmblem(void *original, CompositeEmblemLayer *layers, unsigned op, unsigned seed)
{
	static const char *strings[] = {"first", "second", "third", "fourth", nullptr};
	static const char *ids[] = {"0", "-1", "123456789000", "not a number", "9223372036854775807", "  1234end"};
	unsigned rng = seed;
	auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
	int layer = next(36) - 2;
	emblemSet.iconCount = next(30);
	for (int i = 0; i < MAX_EMBLEM_LAYERS; ++i)
	{
		emblemSet.icons[i].description = strings[next(5)];
		s_emblem[i].icon = layers[i].icon = (short)(next(36) - 3);
	}
	emblemSet.categoryCount = next(14) + 3;
	const auto controller = (ControllerIndex_t)(next(5) - 1);
	const int state = (int)(rng * 1073741827u);
	const int category = next(201) - 100;
	const int index = next(500);
	results.count = next(34) - 2;
	for (int i = 0; i < results.count; ++i)
		results.ids[i] = (short)(next(65536) - 32768);
	args.nesting = next(8);
	const char *argv[] = {"emblemSetClanIdentity", ids[next(6)], "extra"};
	args.argc[args.nesting] = next(3) + 1;
	args.argv[args.nesting] = argv;
	for (int pass = 0; pass < 2; ++pass)
	{
		std::memset(&s, 0, sizeof(s));
		switch (op)
		{
		case 0:
		{
			const char *name = pass ? UI_EmblemGetLayerName(layer) : ((const char *(MS *)(int))original)(layer);
			s.result = name == label ? 1 : *name ? -1 : 0;
			break;
		}
		case 1:
			s.result = pass ? UI_EmblemGetFilterCount(controller, state, category)
			                : ((int (MS *)(ControllerIndex_t, int, int))original)(controller, state, category);
			break;
		case 2:
			s.result = pass ? UI_EmblemGetFilterIconID(controller, state, category, index)
			                : ((short (MS *)(ControllerIndex_t, int, int, int))original)(controller, state, category, index);
			break;
		case 3:
			if (pass) UI_EmblemSetClanIdentity_f();
			else ((void (MS *)())original)();
			break;
		}
		if (!pass)
			expected = s;
	}
	return std::memcmp(&s, &expected, sizeof(s));
}
