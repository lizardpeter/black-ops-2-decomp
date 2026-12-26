// ui/ui_playlists.cpp: the Store playlist tables shared by selection and display code.
#pragma once
#ifdef T6_STORE
struct playlistGametype
{
	const char *scriptName;
	const char *internalName;
	const char *localizedName;
	const char *rules;
};
static_assert(sizeof(playlistGametype) == 0x20, "playlistGametype");

struct playlistEntry
{
	const char *mapname;
	const char *gametype;
	const char *startloc;
	int fullWeight;
	int remainingWeight;
	int ignore;
};
static_assert(sizeof(playlistEntry) == 0x28, "playlistEntry");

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
	unsigned char unknown34[0x50 - 0x34];
	int wagerBet;
	unsigned char unknown54[0x78 - 0x54];
};
static_assert(sizeof(playlistInfo) == 0x78 && __builtin_offsetof(playlistInfo, wagerBet) == 0x50, "playlistInfo");

enum PlaylistLockState : int
{
	PLS_UNLOCKED = 0,
	PLS_FINISHEDSOLO = 7,
	PLS_VISPROFILEVAR = 11
};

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

enum { MAX_PLAYLISTS = 200, MAX_PLAYLIST_GAMETYPES = 64, PLAYLIST_RULE_BUFFER_SIZE = 0x4000, LIVE_MAP_COUNT = 40 };
enum { MAX_PLAYLIST_HISTORY = 8 };
extern playlistInfo playlists[MAX_PLAYLISTS];
extern playlistEntry playlistEntries[];
extern playlistEntry s_defaultPlaylistEntry;  // name made up: what an entry that isn't there reads as
extern playlistGametype gametypes[MAX_PLAYLIST_GAMETYPES];
extern char s_playlistRuleBuffer[PLAYLIST_RULE_BUFFER_SIZE];
extern int s_playlistRuleBufferUsed;
extern int s_playlistRuleBufferBase;
extern const liveMapInfo_t s_liveMaps[LIVE_MAP_COUNT];  // name made up

// ui/ui_playlists.cpp (inlined)
static inline playlistEntry *Playlist_GetEntry(int playlistId, int entry)
{
	if ((unsigned int)playlistId >= MAX_PLAYLISTS || playlists[playlistId].numEntries <= 0 || entry < 0 ||
	    entry >= playlists[playlistId].numEntries)
		return &s_defaultPlaylistEntry;
	return &playlistEntries[playlists[playlistId].baseEntry + entry];
}

int Playlist_GetNumEntries(int playlistId);
int Playlist_GetCurrentId();
playlistGametype *Playlist_FindGametype(const char *gametypeInternalName);
extern playlistCategoryInfo s_playlistCategories[];  // name made up
extern bool s_havePlaylists;     // name made up: LiveStorage_DoWeHavePlaylists returned it
extern int s_currentPlaylistId;  // name made up
#endif
