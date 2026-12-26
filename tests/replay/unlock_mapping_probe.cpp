// Feed cells to the original lookup loop and compare the mappings, group counts and parser state.
#include "bgame/bg_unlockables_store.h"
#include "universal/q_parse_store.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#define MS __attribute__((ms_abi))

void BG_UnlockablesBuildUnlockMapping();
unlockableItemsDataShared s_unlockableItemsShared;
static ParseThreadInfo parser;
static StringTableCell cells[16];
static StringTable table;
static bool missing, bad;
static unsigned calls;
static const char *lists[] = {"aazt", "b", "", "tx", "a", nullptr};

void StringTable_GetAsset(const char *name, const StringTable **asset)
{
	bad |= strcmp(name, "mp/unlockmapping.csv") != 0;
	*asset = missing ? nullptr : &table;
}
char *va(const char *format, ...)
{
	static char name[16];
	va_list ap;
	va_start(ap, format);
	vsnprintf(name, sizeof(name), format, ap);
	va_end(ap);
	return name;
}
int StringTable_LookupRowNumForValue(const StringTable *asset, int column, const char *name)
{
	bad |= asset != &table || column != 0;
	calls = 31 * calls + atoi(name);
	for (int i = 0; i < table.rowCount; ++i)
		if (!strcmp(name, cells[i * table.columnCount].string))
			return i;
	return -1;
}
void Com_BeginParseSession(const char *file)
{
	bad |= strcmp(file, "grouplist") != 0;
	parser.parseInfo[++parser.parseInfoNum].spaceDelimited = true;
}
ParseThreadInfo *Com_GetParseThreadInfo() { return &parser; }
char *Com_ParseExt(const char **text, int allowLineBreaks)
{
	auto &info = parser.parseInfo[parser.parseInfoNum];
	bad |= info.spaceDelimited || allowLineBreaks;
	if (!**text)
	{
		*text = nullptr;
		return info.token;
	}
	info.token[0] = *(*text)++;
	return info.token;
}
itemGroup_t BG_UnlockablesGetItemGroupFromName(const char *name)
{
	calls = 31 * calls + *name;
	return *name == 'x' ? ITEMGROUP_INVALID : static_cast<itemGroup_t>(*name - 'a');
}
extern "C" MS void *Fill(void *dst, int value, size_t n) { return memset(dst, value, n); }
extern "C" MS void Asset(const char *name, const StringTable **asset) { StringTable_GetAsset(name, asset); }
extern "C" MS char *Format(const char *format, int index) { return va(format, index); }
extern "C" MS int Lookup(const StringTable *asset, int column, const char *name)
{
	return StringTable_LookupRowNumForValue(asset, column, name);
}
extern "C" MS void Begin(const char *file) { Com_BeginParseSession(file); }
extern "C" MS ParseThreadInfo *Thread() { return Com_GetParseThreadInfo(); }
extern "C" MS char *Parse(const char **text, int lines) { return Com_ParseExt(text, lines); }
extern "C" MS itemGroup_t Group(const char *name) { return BG_UnlockablesGetItemGroupFromName(name); }

static bool EqualText(const char *a, const char *b)
{
	return a == b || (a && b && !strcmp(a, b));
}

extern "C" int CheckMapping(void (MS *original)(), unlockableItemsDataShared *binary)
{
	static const char *ids[4] = {"0", "3", "19", "12"};
	for (int seed = 0; seed < 30; ++seed)
	{
		missing = seed == 0;
		table = {"mp/unlockmapping.csv", 2 + seed % 3, 4, cells, nullptr};
		for (int i = 0; i < 4; ++i)
		{
			auto *row = cells + i * table.columnCount;
			row[0].string = ids[i];
			row[1].string = lists[(seed + i) % 6];
			if (table.columnCount > 2)
				row[2].string = i == 3 ? nullptr : "unlock";
			if (table.columnCount > 3)
				row[3].string = i == 2 ? nullptr : "reference";
		}
		auto &source = s_unlockableItemsShared;
		for (int i = 0; i < 20; ++i)
		{
			source.unlockMappings[i] = {"stale", "stale"};
			source.itemGroupCount[i] = 20 + i;
			source.itemGroupToUnlock[i] = i;
		}
		*binary = source;
		parser = {};
		calls = 0;
		original();
		if (parser.parseInfoNum || bad)
			return seed + 1;
		unsigned expected = calls;
		parser = {};
		calls = 0;
		BG_UnlockablesBuildUnlockMapping();
		if (parser.parseInfoNum || bad || calls != expected)
			return seed + 101;
		for (int i = 0; i < 20; ++i)
		{
			const auto &a = source.unlockMappings[i];
			const auto &b = binary->unlockMappings[i];
			if (!EqualText(a.name, b.name) || !EqualText(a.stringRef, b.stringRef)
			    || source.itemGroupCount[i] != binary->itemGroupCount[i]
			    || source.itemGroupToUnlock[i] != binary->itemGroupToUnlock[i])
				return seed + 201;
		}
	}
	return 0;
}
