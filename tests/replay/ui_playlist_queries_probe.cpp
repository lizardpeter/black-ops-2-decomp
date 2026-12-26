#include "universal/q_shared.h"
#include "qcommon/qcommon.h"
#include "ui/ui.h"
#include "ui/ui_playlists_store.h"
#include "live/live_groups.h"
#include <cstdio>
#include <cstring>
#define MS __attribute__((ms_abi))

int Playlist_GetPlayerCount(int);
int Playlist_GetMapPacksUsedByPlaylist(int);
#ifndef T6_STORE_SP
playlistEntry *Playlist_GetCurrentEntry(ControllerIndex_t, int);
const char *Playlist_GetLocalizedGametypeName(ControllerIndex_t, int);
#endif
#ifdef T6_STORE_ZM
const char *UI_GetGameTypeDisplayName(const char *, const char *);
#endif

playlistInfo playlists[MAX_PLAYLISTS];
playlistEntry playlistEntries[32], s_defaultPlaylistEntry;
const liveMapInfo_t s_liveMaps[LIVE_MAP_COUNT] = {
	{"A", 0, 1, {}}, {"B", 0, 4, {}}, {"C", 0, 8, {}}, {"D", 0, 16, {}}, {"E", 0, 0x80000000u, {}}
};
sharedUiInfo_t sharedUiInfo;

namespace
{
unsigned trace;
int current, groupOffset, mode;
bool found;
GroupSet groups;
playlistGametype gametype;
unsigned (MS *getCount)(const char *);
char localized[] = "translated", fallback[] = "fallback";
void record(const char *s)
{
	trace = trace * 31 + 1;
	for (; *s; ++s) trace = trace * 31 + (unsigned char)*s;
}
}
extern "C" int MS Format(char *out, int size, const char *fmt, unsigned long long a, const char *b)
{
	if (std::strstr(fmt, "%d"))
		return Com_sprintf(out, size, fmt, (int)a);
	return Com_sprintf(out, size, fmt, (const char *)a, b);
}
extern "C" bool MS Group(const char *path, int *offset, GroupSet **set)
{
	record(path);
	*offset = groupOffset;
	*set = &groups;
	return found;
}
unsigned LiveGroups_GetCount(const char *path) { return getCount(path); }
extern "C" int MS MapIndex(const char *name)
{
	record(name);
	return name[0] == '?' ? -1 : name[0] - 'A';
}
int Live_GetMapIndex(const char *name) { return MapIndex(name); }
int Playlist_GetNumEntries(int id) { return (unsigned)id < MAX_PLAYLISTS ? playlists[id].numEntries : 0; }
extern "C" int MS Current() { trace = trace * 7 + 1; return current; }
int Playlist_GetCurrentId() { return Current(); }
extern "C" playlistGametype *MS Find(const char *name)
{
	record(name);
	return found ? &gametype : nullptr;
}
playlistGametype *Playlist_FindGametype(const char *name) { return Find(name); }
extern "C" int MS Compare(const char *a, const char *b) { return I_stricmp(a, b); }
extern "C" const char *MS Translate(const char *s)
{
	record(s);
	if (std::strstr(s, "_CAPS"))
		return mode ? s : localized;
	return mode == 2 ? fallback : localized;
}
const char *UI_SafeTranslateString(const char *s) { return Translate(s); }

extern "C" int CheckQuery(char *image, const unsigned *layout, void *fn, unsigned op, unsigned seed)
{
	unsigned rng = seed;
	auto next = [&](unsigned n) { rng = rng * 1664525u + 1013904223u; return (rng >> 8) % n; };
	found = next(2);
	mode = next(3);
	trace = 0;
	if (op == 0)
	{
		auto *counts = (unsigned *)(image + layout[0]);
		auto *touched = (bool *)(image + layout[1]);
		getCount = (decltype(getCount))(image + layout[2]);
		groups.start = next(800);
		groups.capacity = next(16);
		groupOffset = (int)next(24) - 12;
		for (int i = 0; i < 16; ++i)
			counts[groups.start + i] = next(1 << 24) << 8;
		const int id = (int)(next(1 << 24) << 8);
		*touched = false;
		int expected = ((int (MS *)(int))fn)(id);
		const unsigned events = trace;
		bool touchedCounts = *touched;
		*touched = false;
		trace = 0;
		return expected != Playlist_GetPlayerCount(id) || trace != events || *touched != touchedCounts;
	}
	auto *table = (playlistInfo *)(image + layout[3]);
	auto *entries = (playlistEntry *)(image + layout[4]);
	auto *empty = (playlistEntry *)(image + layout[5]);
	current = seed % 13 ? (int)next(MAX_PLAYLISTS) : seed % 2 ? -1 : MAX_PLAYLISTS;
	if ((unsigned)current < MAX_PLAYLISTS)
	{
		playlists[current].numEntries = (int)next(18) - 2;
		playlists[current].baseEntry = next(16);
		table[current] = playlists[current];
	}
	const char *maps[] = {"A", "B", "C", "D", "E", "?"};
	const char *types[] = {"tdm", "ctf", "dm", "CTF", "unknown"};
	for (int i = 0; i < 32; ++i)
	{
		playlistEntries[i].mapname = maps[next(6)];
		playlistEntries[i].gametype = types[next(5)];
		entries[i] = playlistEntries[i];
	}
	s_defaultPlaylistEntry.gametype = "";
	s_defaultPlaylistEntry.mapname = "";
	*empty = s_defaultPlaylistEntry;
	if (op == 1)
	{
		std::memcpy(image + layout[6], s_liveMaps, sizeof(s_liveMaps));
		int expected = ((int (MS *)(int))fn)(current);
		const unsigned events = trace;
		trace = 0;
		return expected != Playlist_GetMapPacksUsedByPlaylist(current) || trace != events;
	}
#ifndef T6_STORE_SP
	const int index = seed % 11 ? (int)next(20) - 3 : 255;
	if (op == 2)
	{
		auto *a = ((playlistEntry *(MS *)(ControllerIndex_t, int))fn)(CONTROLLER_INDEX_0, index);
		auto *b = Playlist_GetCurrentEntry(CONTROLLER_INDEX_0, index);
		return b == &s_defaultPlaylistEntry ? a != empty : a != entries + (b - playlistEntries);
	}
	gametype.localizedName = "localized game type";
	auto *info = (sharedUiInfo_t *)(image + layout[7]);
	info->numGameTypes = sharedUiInfo.numGameTypes = next(4);
	for (int i = 0; i < 3; ++i)
	{
		auto &type = sharedUiInfo.gameTypes[i];
		std::strcpy(type.gameType, types[i]);
		std::sprintf(type.gameTypeName, "NAME_%d", i);
		std::sprintf(type.gameTypeNameCaps, "CAPITAL_%d", i);
		info->gameTypes[i] = type;
	}
	const char *a = nullptr, *b = nullptr;
	unsigned events = 0;
	if (op == 3)
	{
		a = ((const char *(MS *)(ControllerIndex_t, int))fn)(CONTROLLER_INDEX_0, index);
		events = trace;
		trace = 0;
		b = Playlist_GetLocalizedGametypeName(CONTROLLER_INDEX_0, index);
	}
#ifdef T6_STORE_ZM
	else
	{
		const char *name = types[next(5)];
		const char *map = next(4) ? maps[next(6)] : nullptr;
		a = ((const char *(MS *)(const char *, const char *))fn)(name, map);
		events = trace;
		trace = 0;
		b = UI_GetGameTypeDisplayName(name, map);
	}
#endif
	return trace != events || !a || !b || std::strcmp(a, b);
#else
	return -1;
#endif
}
