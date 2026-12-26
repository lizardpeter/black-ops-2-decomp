// enhanced/client_mp/party_return_menu.cpp: the lobby a match goes back to (P0197, B0879).
//
// The game picks the menu to open after a match (or an error) from the session's kind. An offline session is split screen
// to it, whatever else it is, so the offline private match of --custom-games (P0012) came back as the split screen
// lobby, with split screen as its game mode: class sets are for private matches, and the next match's Choose Class
// menu drew a set's name that wasn't there and crashed (B0252's way). Here such a session goes back to the lobby it
// started from. Everything else is the
// original's (src/qcommon/common_store.cpp). Multiplayer and Zombies.
#if defined(T6_STORE) && !defined(T6_STORE_SP)
#include "client_mp/party.h"
#include "enhanced/custom_games.h"
#include "qcommon/qcommon.h"

extern PartyData_s g_lobbyData, g_partyData;
extern "C" unsigned int store_sessionModeFlags;
extern "C" unsigned int store_143ED8224;  // the game mode bits Com_GameMode_IsMode tests

namespace {

enum : unsigned  // store_sessionModeFlags
{
	SESSION_OFFLINE = 1,
	SESSION_SYSTEM_LINK = 2,
};
enum : unsigned  // store_143ED8224: 1 << the mode StoreLuiTransitionToMenu is given
{
	GAME_PRIVATE = 1 << 1,
	GAME_SPLIT_SCREEN = 1 << 2,
	GAME_3 = 1 << 3,
	GAME_THEATER = 1 << 5,
	GAME_LEAGUE = 1 << 6,
};
enum  // what 1404071C0 opens (names made up, from the menus it names)
{
	MENU_NONE = -1,
	MENU_MAIN_LOBBY = 1,
	MENU_PARTY = 2,
	MENU_SPLIT_SCREEN_LOBBY = 0xB,
	MENU_SYSTEM_LINK = 0xC,
	MENU_PARTY_3 = 0xE,
	MENU_LEAGUE_PARTY = 0xF,
	MENU_PUBLIC_LOBBY = 0x10,
	MENU_LOBBY_3 = 0x11,
	MENU_PRIVATE_LOBBY = 0x12,
	MENU_LEAGUE_LOBBY = 0x13,
	MENU_LOCAL_LOBBY = 0x14,
	MENU_THEATER_LOBBY = 0x15,
};

}  // namespace

// 140430860 (name unknown)
int sub_140430860()
{
	const unsigned session = store_sessionModeFlags, game = store_143ED8224;
	if (g_lobbyData.inParty == 0)
	{
		if ((session & SESSION_SYSTEM_LINK) && (clientGameStates[0].flags & 1))
			return MENU_SYSTEM_LINK;
		if ((session & SESSION_OFFLINE) || (game & GAME_SPLIT_SCREEN))
			return MENU_SPLIT_SCREEN_LOBBY;
		if (g_partyData.inParty == 0)
			return MENU_NONE;
		return game & GAME_3 ? MENU_PARTY_3 : game & GAME_LEAGUE ? MENU_LEAGUE_PARTY : MENU_PARTY;
	}
	if (session & SESSION_OFFLINE)
		return CustomGames_UsesLocalHost() ? MENU_PRIVATE_LOBBY : MENU_SPLIT_SCREEN_LOBBY;  // P0197
	if (session & SESSION_SYSTEM_LINK)
		return MENU_LOCAL_LOBBY;
	if (game == 0)
		return MENU_MAIN_LOBBY;
	if (game & GAME_3)
		return MENU_LOBBY_3;
	if (game & GAME_LEAGUE)
		return MENU_LEAGUE_LOBBY;
	if (game & GAME_PRIVATE)
		return MENU_PRIVATE_LOBBY;
	return game & GAME_THEATER ? MENU_THEATER_LOBBY : MENU_PUBLIC_LOBBY;
}
#endif
