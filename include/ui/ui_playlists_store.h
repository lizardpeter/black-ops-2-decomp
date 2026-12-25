// ui/ui_playlists.cpp (Store builds): the playlists, their categories, and the maps the online service knows
#pragma once
#ifdef T6_STORE
struct playlistInfo  // only what is used here is named
{
	const char *name;
	const char *description;
	const char *lockdescription;
	const char *iconName;
	const char *rules;
	int category;
	int baseEntry;  // its first in playlistEntries
	int numEntries;
	unsigned char unknown34[0x78 - 0x34];
};
static_assert(sizeof(playlistInfo) == 0x78, "playlistInfo");

struct playlistCategoryInfo  // name made up; only what is used here is named
{
	const char *name;
	const char *filterName;
	unsigned char unknown10[0x4C - 0x10];
	int numPlaylists;
	unsigned char unknown50[0x60 - 0x50];
	int superCategory;
	unsigned char unknown64[0x70 - 0x64];
};
static_assert(sizeof(playlistCategoryInfo) == 0x70, "playlistCategoryInfo");

struct liveMapInfo_t  // name made up
{
	const char *name;
	int unknown8;
	unsigned int mapSource;  // a bit of the content pack it is in
	unsigned char unknown10[8];
};
static_assert(sizeof(liveMapInfo_t) == 0x18, "liveMapInfo_t");

enum { MAX_PLAYLISTS = 200, LIVE_MAP_COUNT = 40 };
extern playlistInfo playlists[MAX_PLAYLISTS];
extern playlistCategoryInfo s_playlistCategories[];  // name made up
extern const liveMapInfo_t s_liveMaps[LIVE_MAP_COUNT];  // name made up
extern bool s_havePlaylists;     // name made up: LiveStorage_DoWeHavePlaylists returned it
extern int s_currentPlaylistId;  // name made up
#endif
