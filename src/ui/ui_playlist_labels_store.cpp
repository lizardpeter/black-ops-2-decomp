// ui/ui_playlists.cpp: the labels shown by the playlist browser.
#define T6_SOURCE "ui/ui_playlists.cpp"
#ifdef T6_STORE
#include <stdio.h>
#include "universal/q_shared.h"
#include "qcommon/qcommon.h"
#include "ui/ui.h"
#include "ui/ui_playlists_store.h"
#include "ui/ui_conversions_store.h"

extern "C" bool s_playlistsReady;
extern "C" unsigned char s_liveStatsSessionFlags;
void UI_OpenMenu(LocalClientNum_t localClientNum, const char *menuName);
void UI_ReplaceConversions(const char *sourceString, ConversionArguments *arguments, char *outputString,
                           int outputStringSize);
PlaylistLockState Playlist_IsLocked(ControllerIndex_t controllerIndex, int playlistId);

static bool CheckPlaylistData()
{
	if (s_playlistsReady)
		return true;
	if (!(s_liveStatsSessionFlags & 2))  // SESSIONMODE_SYSTEMLINK
		UI_OpenMenu(primaryLocalClient, "popup_gettingdata");
	return false;
}

#ifndef T6_STORE_SP
// 0071D4B0  ui/ui_playlists.cpp:1719 (140410A20)
const char *Playlist_GetPlaylistName(ControllerIndex_t controllerIndex, int playlistId)
{
	if (!CheckPlaylistData())
		return nullptr;
	if (Playlist_IsLocked(controllerIndex, playlistId) == PLS_FINISHEDSOLO)
		return UI_SafeTranslateString("MPUI_PLAYLIST_CATEGORY_FINISHEDSOLO");
	if (Playlist_IsLocked(controllerIndex, playlistId) == PLS_VISPROFILEVAR)
		return UI_SafeTranslateString("UIPLS_PLAYLIST_CATEGORY_NOTVISIBLE");
	// B1356: both label getters trust the playlist ID without the server's range assertion.
	return playlists[playlistId].name;
}
#endif

// 0071A450  ui/ui_playlists.cpp:1792 (140410AC0)
const char *Playlist_GetPlaylistDescription(ControllerIndex_t, int playlistId)
{
	if (!CheckPlaylistData())
		return "";
	const playlistInfo &playlist = playlists[playlistId];  // B1356
	const int bet = playlist.wagerBet;
	if (!bet)
		return playlist.description;
	const char *points = UI_SafeTranslateString("MENU_POINTS");
	char value[512], converted[1024];
	sprintf(value, "%d", bet);
	ConversionArguments args = {1, {value}};
	UI_ReplaceConversions(points, &args, converted, sizeof(converted));
	const char *amount = va("%s", converted);
	const char *buyIn = UI_SafeTranslateString("MPUI_WAGERMATCH_BUY_IN");
	return va("%s\n%s %s", playlist.description, buyIn, amount);
}
#endif
