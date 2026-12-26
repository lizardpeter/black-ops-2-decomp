// ui/ui_playlists.cpp: player counts, map packs and localized playlist entries.
#define T6_SOURCE "ui/ui_playlists.cpp"
#ifdef T6_STORE
#include "universal/q_shared.h"
#include "qcommon/qcommon.h"
#include "ui/ui.h"
#include "ui/ui_playlists_store.h"
#include "live/live_groups.h"

int Live_GetMapIndex(const char *mapname);

// 140410940, the player count used by the playlist browser
int Playlist_GetPlayerCount(int playlistId)
{
	char path[1024];
	Com_sprintf(path, sizeof(path), "playlist/%d", playlistId);
	return (int)LiveGroups_GetCount(path);
}

// 0071A5F0  ui/ui_playlists.cpp:2052 (140411070)
int Playlist_GetMapPacksUsedByPlaylist(int playlistId)
{
	unsigned packs = 0;
	const int count = Playlist_GetNumEntries(playlistId);
	for (int i = 0; i < count; ++i)
	{
		const int map = Live_GetMapIndex(Playlist_GetEntry(playlistId, i)->mapname);
		// B1344: unlike PartyHost_MapIsAcceptable this checks only the lower bound.
		packs |= map < 0 ? 2u : s_liveMaps[map].mapSource;
	}
	return (int)packs;
}

#ifndef T6_STORE_SP
// 140411D30, name made up: Playlist_GetEntry for the current playlist.
playlistEntry *Playlist_GetCurrentEntry(ControllerIndex_t, int entryNum)
{
	return Playlist_GetEntry(Playlist_GetCurrentId(), entryNum);
}

// 00713850  ui/ui_main.cpp:1622 (1403FE1E0 in Zombies, inlined in MP)
#ifndef T6_STORE_ZM
static
#endif
const char *UI_GetGameTypeDisplayName(const char *pszGameType, const char *pszMap)
{
	for (int i = 0; i < sharedUiInfo.numGameTypes; ++i)
	{
		const gameTypeInfo &info = sharedUiInfo.gameTypes[i];
		if (I_stricmp(pszGameType, info.gameType))
			continue;
		if (!pszMap)
			return UI_SafeTranslateString(info.gameTypeName);
		char gameTypeString[64] = {};
		Com_sprintf(gameTypeString, sizeof(gameTypeString), "%s_%s_CAPS", info.gameTypeName, pszMap);
		const char *translated = UI_SafeTranslateString(gameTypeString);
		if (I_stricmp(translated, gameTypeString))
			return translated;
		return UI_SafeTranslateString(info.gameTypeNameCaps);
	}
	return pszGameType;
}

// 0071DC20  ui/ui_playlists.cpp:2716 (140412160)
const char *Playlist_GetLocalizedGametypeName(ControllerIndex_t localControllerIndex, int entryNum)
{
	if (entryNum == 0xFF)
		return "";
	const playlistEntry *entry = Playlist_GetCurrentEntry(localControllerIndex, entryNum);
	playlistGametype *type = Playlist_FindGametype(entry->gametype);
#ifdef T6_STORE_ZM
	(void)type;
	return UI_GetGameTypeDisplayName(entry->gametype, entry->mapname);
#else
	if (type)
		return type->localizedName;
	// B1345: a known game type on the fallback path is translated twice.
	return UI_SafeTranslateString(UI_GetGameTypeDisplayName(entry->gametype, nullptr));
#endif
}
#endif
#endif
