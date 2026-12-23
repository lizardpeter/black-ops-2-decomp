// ui/ui_playlists.cpp, enhanced (P0156; Store ZM): the unreleased Zombies maps are known to need their pack.
//
// The exe has a table of its maps with the pack each is from. The nine maps are not in it, and a playlist with a map
// that is not counts as one of the base game's only. So a playlist of theirs, which says that it needs the pack
// (`dlc 7`, enhanced/demonware/local_playlists.cpp), was never playable: "Not everyone in your party has required
// content to play this map" (B0216).
#if defined(T6_STORE) && defined(T6_STORE_ZM)
#include <stddef.h>

bool Content_IsUnreleasedMap(const char *name);  // enhanced/qcommon/content_store.cpp
int Live_GetMapIndex(const char *mapname);

struct MapSource
{
	const char *mapname;
	int unknown8;
	int source;
	const char *title;
};
static_assert(sizeof(MapSource) == 0x18 && offsetof(MapSource, source) == 0xC, "MapSource");
extern "C" const MapSource s_mapSources[41];

struct StorePlaylist
{
	unsigned char unknown0[0x2C];
	int baseEntry;
	int numEntries;
	unsigned char unknown34[0x44];
};
static_assert(sizeof(StorePlaylist) == 0x78, "StorePlaylist");
struct StorePlaylistEntry
{
	const char *mapname;
	unsigned char unknown8[0x20];
};
static_assert(sizeof(StorePlaylistEntry) == 0x28, "StorePlaylistEntry");
constexpr int playlistCount = 200, packBaseGame = 2, packDlc5 = 0x100;
extern "C" StorePlaylist playlists[playlistCount];
extern "C" StorePlaylistEntry playlistEntries[];

// Store ZM 140412400
int Playlist_GetMapPacksUsedByPlaylist(int playlistId)
{
	if ((unsigned)playlistId >= (unsigned)playlistCount)
		return 0;
	int packs = 0;
	for (int i = 0; i < playlists[playlistId].numEntries; ++i)
	{
		const char *map = playlistEntries[playlists[playlistId].baseEntry + i].mapname;
		const int index = Live_GetMapIndex(map);
		packs |= index >= 0 ? s_mapSources[index].source : Content_IsUnreleasedMap(map) ? packDlc5 : packBaseGame;
	}
	return packs;
}
#endif
