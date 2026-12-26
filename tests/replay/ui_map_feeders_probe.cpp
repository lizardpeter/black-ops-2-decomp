#include "universal/q_shared.h"
#include "universal/dvar.h"
#include "ui/ui_shared.h"
#include "ui/ui_register_dvars.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#define MS __attribute__((ms_abi))

int UI_GetMapCount();
int UI_GetMapIdForNum(int);
char *UI_GetMapLoadNameForCurrentIndex(int);
void UI_OverrideCursorPos_Maps(UIContextIndex_t, listBoxDef_s *);
sharedUiInfo_t sharedUiInfo;
const dvar_t *ui_showDLCMaps, *ui_preview, *ui_mapPackChanged;
extern "C" { unsigned store_143ED8224; }

namespace
{
struct State
{
	int result, calls, ids[512];
	int changes, target, source, integer;
	char value[32];
};
State out, expected;
dvar_t show, preview, changed;
unsigned available;
void *copy;

bool MS Available(dlcIndex_t index)
{
	out.ids[out.calls++] = index;
	return (available & (1u << (unsigned)index)) != 0;
}
void MS Set(dvar_t *d, DvarValue value, DvarSetSource source)
{
	++out.changes;
	out.target = d == &changed ? 1 : d == &preview ? 2 : -1;
	out.source = source;
	if (d->type == DVAR_TYPE_STRING)
		std::snprintf(out.value, sizeof(out.value), "%s", value.string);
	else
		out.integer = d->type == DVAR_TYPE_BOOL ? value.enabled : value.integer;
}
int MS Atoi(const char *s) { return std::atoi(s); }
}
void I_strncpyz(char *dest, const char *src, int size)
{
	((void (MS *)(char *, const char *, int))copy)(dest, src, size);
}
int I_stricmp(const char *a, const char *b) { return strcasecmp(a, b); }
int I_strnicmp(const char *a, const char *b, int n) { return strncasecmp(a, b, n); }
int I_strcmp(const char *a, const char *b) { return std::strcmp(a, b); }
bool Content_PlayerHasDLCForMapPackIndex(dlcIndex_t index) { return Available(index); }
void Dvar_SetVariant(dvar_t *d, DvarValue v, DvarSetSource src) { Set(d, v, src); }

extern "C" void *MapHook(int i)
{
	void *hooks[] = {(void *)Available, (void *)Set, (void *)Atoi};
	return hooks[i];
}
extern "C" int CheckMap(unsigned char *image, unsigned *layout, unsigned rva, unsigned op, unsigned seed)
{
	copy = image + layout[5];
	unsigned rng = seed;
	auto next = [&](int n) { rng = rng * 1664525u + 1013904223u; return int((rng >> 8) % n); };
	sharedUiInfo.mapCount = seed % 129;
	for (int i = 0; i < 128; ++i)
	{
		auto &map = sharedUiInfo.mapList[i];
		map.mapPackTypeIndex = dlcIndex_t(next(10));
		std::snprintf(map.mapLoadName, sizeof(map.mapLoadName), "map_%d", i);
	}
	int num = next(sharedUiInfo.mapCount + 5) - 2;
	available = next(1024);
	store_143ED8224 = next(16);
	show.name = "ui_showDLCMaps";
	changed.name = "ui_mapPackChanged";
	preview.name = "ui_preview";
	show.type = changed.type = DVAR_TYPE_BOOL;
	show.current.enabled = next(2);
	changed.current.enabled = next(3) == 0;
	if (!next(4))
	{
		show.type = DVAR_TYPE_STRING;
		show.current.string = next(2) ? "1" : "0";
	}
	if (!next(4))
	{
		changed.type = DVAR_TYPE_STRING;
		changed.current.string = next(2) ? "1" : "0";
	}
	preview.type = DVAR_TYPE_STRING;
	preview.current.string = next(2) ? "map_0" : "default";
	if (!next(5))
	{
		static const char *names[] = {"map_0", "map_1", "map_2"};
		preview.type = DVAR_TYPE_ENUM;
		preview.current.integer = next(3);
		preview.domain.enumeration = {next(2) ? 3 : 0, names};
	}
	ui_preview = next(10) ? &preview : nullptr;
	ui_mapPackChanged = next(10) ? &changed : nullptr;
	ui_showDLCMaps = next(10) ? &show : nullptr;
	auto &original = *reinterpret_cast<sharedUiInfo_t *>(image + layout[0]);
	original.mapCount = sharedUiInfo.mapCount;
	std::memcpy(original.mapList, sharedUiInfo.mapList, sizeof(original.mapList));
	*reinterpret_cast<const dvar_t **>(image + layout[1]) = ui_showDLCMaps;
	*reinterpret_cast<const dvar_t **>(image + layout[2]) = ui_preview;
	*reinterpret_cast<const dvar_t **>(image + layout[3]) = ui_mapPackChanged;
	*reinterpret_cast<unsigned *>(image + layout[4]) = store_143ED8224;
	auto *fn = image + rva;
	for (int pass = 0; pass < 2; ++pass)
	{
		out = {};
		switch (op)
		{
		case 0:
			out.result = pass ? UI_GetMapCount() : ((int (MS *)())fn)();
			break;
		case 1:
			out.result = pass ? UI_GetMapIdForNum(num) : ((int (MS *)(int))fn)(num);
			break;
		case 2:
		{
			char *name = pass ? UI_GetMapLoadNameForCurrentIndex(num) : ((char *(MS *)(int))fn)(num);
			auto *maps = pass ? sharedUiInfo.mapList : original.mapList;
			out.result = int((uintptr_t)name - (uintptr_t)maps[0].mapLoadName);
			break;
		}
		case 3:
		{
			listBoxDef_s list{};
			list.cursorPos[0] = num;
			if (pass) UI_OverrideCursorPos_Maps(UI_CONTEXT_0, &list);
			else ((void (MS *)(UIContextIndex_t, listBoxDef_s *))fn)(UI_CONTEXT_0, &list);
			out.result = list.cursorPos[0];
			break;
		}
		}
		if (!pass) expected = out;
	}
	if (expected.result != out.result) return 1;
	if (expected.calls != out.calls || std::memcmp(expected.ids, out.ids, sizeof(out.ids))) return 2;
	return std::memcmp(&expected, &out, sizeof(out)) ? 3 : 0;
}
