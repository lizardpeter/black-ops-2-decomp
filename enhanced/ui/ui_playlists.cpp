// ui/ui_playlists.cpp, enhanced (P0156, P0158; Store ZM): the unreleased Zombies maps are known to need their pack, and
// there is room for them in Solo Play and in Public Match.
//
// P0156. The exe has a table of its maps with the pack each is from. The nine maps are not in it, and a playlist with a
// map that is not counts as one of the base game's only. So a playlist of theirs, which says that it needs the pack
// (`dlc 7`, enhanced/demonware/local_playlists.cpp), was never playable: "Not everyone in your party has required
// content to play this map" (B0216).
//
// P0158. The playlist file's categories (in Zombies: start locations) and supercategories (maps) go into two arrays of
// 32, one after the other, with the rules' text right behind them:
//
//     1440B0C50 categories[32] | 1440B1A50 supercategories[32] | 1440B2850 rules, 0x4000 bytes
//
// The reader, Playlist_ParsePlaylists (14040C3A0), checks neither count (B0215). Solo and Public Match each have their
// own category for a start location, so the released maps and the nine unreleased ones need 37. Everything the reader
// does goes through three counters it sets before it opens its parse session: the last category's index, the last
// supercategory's, and how much of the rules' text is used. So when that session opens, here the supercategories
// start at index 32 and the rules' text behind them:
//
//     1440B0C50 categories[64] | 1440B2850 supercategories[32] (index 32 to 63) | 1440B3650 rules, 0x3200 bytes
//
// A supercategory's index is only a name for it: the reader and the menus look it up, the reader by the id in the file.
// Its search goes through the 33rd category and those after it too, so those can't have a supercategory's id.
// The two functions that go through the arrays for the menus stop at 32 in the exe, and here at 64. Nothing else has the
// arrays' size.
#if defined(T6_STORE) && defined(T6_STORE_ZM)
#include "client/client.h"
#include "client_mp/party.h"
#include "lui/hks.h"
#include "qcommon/qcommon.h"
#include "ui/ui.h"
#include "universal/q_shared.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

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
	unsigned char unknown0[0x28];
	int category;  // -1: none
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

// A category or a supercategory
struct StorePlaylistCategory
{
	const char *ref;
	const char *filter;
	const char *name;
	const char *description;
	const char *lockDescription;
	const char *icon;
	const char *dlcRequiredPopupTitle;
	const char *dlcRequiredPopupDesc;
	int unlockXp;
	int unlockPLevel;
	unsigned char unknown48[4];
	int playlistCount;
	const char *rules;
	bool hideIfMissingDlc;
	bool directToStoreIfMissingDlc;
	unsigned char unknown5A[6];
	int supercategory;  // a category's
	unsigned int dlc;
	int minUserTier;
	int unknown6C;
};
static_assert(sizeof(StorePlaylistCategory) == 0x70, "StorePlaylistCategory");
static_assert(offsetof(StorePlaylistCategory, playlistCount) == 0x4C, "StorePlaylistCategory::playlistCount");
static_assert(offsetof(StorePlaylistCategory, supercategory) == 0x60, "StorePlaylistCategory::supercategory");

constexpr int originalCount = 32, categoryCount = 64, supercategoryFirst = 32, supercategoryEnd = 64;
extern "C" StorePlaylistCategory playlistCategories[categoryCount];
extern "C" StorePlaylistCategory playlistSupercategories[supercategoryEnd];  // 1440B1A50, inside the categories' room
extern "C" int playlistSupercategoryLast;               // the last one's index, -1 at first
extern "C" int playlistRulesBase, playlistRulesUsed;    // the last block's rules, and the end of the text

// Com_BeginParseSession's state of a thread (Store ZM: 16 sessions of 0x440 bytes)
struct StoreParseInfo
{
	char token[1024];
	int tokenType;
	int lines;
	bool ungetToken;
	bool spaceDelimited;
	bool keepStringQuotes;
	bool csv;
	bool negativeNumbers;
	bool numbers;
	const char *extraWordCharacters;
	const char *errorPrefix;
	const char *warningPrefix;
	int backupLines;
	const char *backupText;
	const char *parseFile;
};
static_assert(sizeof(StoreParseInfo) == 0x440 && offsetof(StoreParseInfo, backupLines) == 0x428, "StoreParseInfo");
struct StoreParseThreadInfo
{
	StoreParseInfo parseInfo[16];
	int parseInfoNum;
};
StoreParseThreadInfo *Com_GetParseThreadInfo();

// Store ZM 140471C70: opens a parse session. The playlists' (14040C50B) comes after the reader cleared its counters.
void Com_BeginParseSession(const char *filename)
{
	StoreParseThreadInfo *parse = Com_GetParseThreadInfo();
	if (parse->parseInfoNum == 15)
		Com_Error(ERR_FATAL, "\x15" "Com_BeginParseSession: session overflow trying to parse %s\n", filename);
	StoreParseInfo &pi = parse->parseInfo[++parse->parseInfoNum];
	pi.lines = 1;
	pi.ungetToken = false;
	pi.spaceDelimited = true;
	pi.keepStringQuotes = false;
	pi.csv = false;
	pi.negativeNumbers = false;
	pi.numbers = true;
	pi.errorPrefix = pi.warningPrefix = pi.extraWordCharacters = "";
	pi.backupLines = 0;
	pi.backupText = nullptr;
	pi.parseFile = filename;

	if (strcmp(filename, "playlists") == 0)
	{
		// the reader cleared the original's categories, and nothing else of what the arrays now have
		memset(playlistCategories + originalCount, 0, (categoryCount - originalCount) * sizeof(StorePlaylistCategory));
		memset(playlistSupercategories + supercategoryFirst, 0,
		       (supercategoryEnd - supercategoryFirst) * sizeof(StorePlaylistCategory));
		playlistSupercategoryLast = supercategoryFirst - 1;
		playlistRulesBase = playlistRulesUsed =
		    (supercategoryEnd - supercategoryFirst) * (int)sizeof(StorePlaylistCategory);
	}
}

// One of the 48 rows the exe has for map packs (enhanced/qcommon/content_store.cpp), as the menus read them
struct StoreContentPackRow
{
	unsigned int flag;
	char name[0x110];
	int kind;  // 1: only while the session mode has flag 4
	bool installed;
	bool owned;
};
static_assert(sizeof(StoreContentPackRow) == 0x11C, "StoreContentPackRow");
static_assert(offsetof(StoreContentPackRow, kind) == 0x114, "StoreContentPackRow::kind");
extern "C" StoreContentPackRow s_contentPacks[48];
extern "C" unsigned int s_contentPacksExtra;
extern "C" unsigned int store_sessionModeFlags;

struct StoreUserTier
{
	int tier;
	unsigned char unknown4[0x116C];
};
static_assert(sizeof(StoreUserTier) == 0x1170, "StoreUserTier");
extern "C" StoreUserTier s_userTiers[];
extern "C" bool s_playlistsReady;

// UI_ReplaceConversions' arguments (the server's ConversionArguments)
struct StoreConversionArguments
{
	int argCount;
	const char *args[9];
};

int Playlist_GetPlayerCount(int playlistId);
int Playlist_GetCategoryLockState(ControllerIndex_t controllerIndex, int categoryId);
const char *Playlist_GetUnlockLevelText(int unused, int categoryId);
void Playlist_PushPlaylists(int categoryId, lua_State *s);
unsigned int Party_GetMapPacks(const PartyData_s *party);
void UI_OpenErrorPopup(LocalClientNum_t localClientNum, const char *name);
void UI_ReplaceConversions(const char *source, const StoreConversionArguments *arguments, char *dest, int size);
void *lua_newtableobject(lua_State *s, int arraySize, int hashSize);
void hksi_lua_pushlstring(lua_State *s, const char *text, size_t length);
void lua_setfield(lua_State *s, int index, const char *k);
void lua_settable(lua_State *s, int index);
Material *Material_RegisterHandle(const char *name, int imageTrack, bool errorIfMissing, int waitTime);
extern lua_State *LUI_luaVM;

namespace
{
unsigned int PlayersMapPacks()
{
	unsigned int packs = packBaseGame;
	for (const StoreContentPackRow &row : s_contentPacks)
		if (row.flag != 1 && row.installed && row.owned && (row.kind != 1 || (store_sessionModeFlags & 4)))
			packs |= row.flag;
	return packs | s_contentPacksExtra;
}

ControllerIndex_t PrimaryController()
{
	const ClientGameState &client = clientGameStates[primaryLocalClient];
	return client.localClientNum == primaryLocalClient ? client.controllerIndex : (ControllerIndex_t)-1;
}

// whether the playlists are here; the menus say that they are being fetched when not
bool PlaylistsReady()
{
	if (!s_playlistsReady && !(store_sessionModeFlags & 2))
		UI_OpenErrorPopup(primaryLocalClient, "popup_gettingdata");
	return s_playlistsReady;
}

void PushTable(lua_State *s)
{
	void *table = lua_newtableobject(s, 0, 0);
	s->top->t = TTABLE;
	s->top->v.ptr = table;
	++s->top;
}

// A nil for no string, as lua_pushstring
void SetString(lua_State *s, const char *key, const char *text)
{
	if (text)
		hksi_lua_pushlstring(s, text, strlen(text));
	else
		(s->top++)->t = TNIL;
	lua_setfield(s, -2, key);
}

// 0x15 marks a text as localized already
void SetLocalized(lua_State *s, const char *key, const char *text)
{
	char marked[0x400];
	Com_sprintf(marked, sizeof(marked), "\x15%s\x14", text);
	SetString(s, key, marked);
}

void SetNumber(lua_State *s, const char *key, int number)
{
	lua_pushnumber(s, (float)number);
	lua_setfield(s, -2, key);
}

void SetBoolean(lua_State *s, const char *key, bool value)
{
	lua_pushboolean(s, value);
	lua_setfield(s, -2, key);
}

void SetIcon(lua_State *s, const char *name)
{
	if (!name || !*name)
		return;
	s->top->v.ptr = Material_RegisterHandle(name, 3, true, -1);
	s->top->t = TLIGHTUSERDATA;
	++s->top;
	lua_setfield(s, -2, "icon");
}

const char *CategoryDescription(int category, int lock, char (&text)[0x400])
{
	switch (lock)
	{
	case 0:
		return PlaylistsReady() ? playlistCategories[category].description : "";
	case 2:
		return Playlist_GetUnlockLevelText(0, category);
	case 3:
	{
		const int level = PlaylistsReady() ? playlistCategories[category].unlockPLevel : 0x7FFFFFFF;
		const char *format = UI_SafeTranslateString("CLASS_PRESTIGE_UNLOCK_DESC");
		char number[0x200];
		sprintf(number, "%d", level);
		const StoreConversionArguments arguments = {1, {number}};
		UI_ReplaceConversions(format, &arguments, text, sizeof(text));
		return text;
	}
	case 8:
		return UI_SafeTranslateString("MP_PLAYLIST_MAPS_NOT_ENABLED");
	case 9:
		return UI_SafeTranslateString("MPUI_PLAYLIST_REQUIRES_DLC");
	case 11:
		return UI_SafeTranslateString("UIPLS_PLAYLIST_NOTVISIBLE_DESC");
	default:
		return "";
	}
}
}  // namespace

// Store ZM 140413520 (Engine.GetPlaylistSuperCategories): a list of the supercategories in the table on the stack
void Playlist_PushSupercategories(lua_State *s)
{
	int listed = 1;
	for (int i = supercategoryFirst; i < supercategoryEnd; ++i)
	{
		const StorePlaylistCategory &super = playlistSupercategories[i];
		if (!super.playlistCount || (super.hideIfMissingDlc && (super.dlc & ~PlayersMapPacks())))
			continue;
		lua_pushnumber(s, (float)listed++);
		PushTable(s);
		SetNumber(LUI_luaVM, "index", i);
		SetLocalized(s, "name", super.name);
		SetString(LUI_luaVM, "loadName", super.ref);
		SetLocalized(s, "description", super.description);
		int players = 0;
		for (int p = 0; p < playlistCount; ++p)
			if (playlists[p].numEntries && playlists[p].category != -1 &&
			    playlistCategories[playlists[p].category].playlistCount &&
			    playlistCategories[playlists[p].category].supercategory == i)
				players += Playlist_GetPlayerCount(p);
		SetNumber(s, "playerCount", players);
		SetIcon(LUI_luaVM, super.icon);
		SetString(LUI_luaVM, "filter", super.filter);
		lua_settable(s, -3);
	}
}

// Store ZM 1404138A0 (Engine.GetPlaylistCategories): the same for the categories of a supercategory, or of all (-1)
void Playlist_PushCategories(int supercategory, lua_State *s)
{
	int listed = 1;
	const ControllerIndex_t controller = PrimaryController();
	for (int i = 0; i < categoryCount; ++i)
	{
		const StorePlaylistCategory &category = playlistCategories[i];
		if ((supercategory != -1 && category.supercategory != supercategory) || !category.playlistCount ||
		    (category.hideIfMissingDlc && (category.dlc & ~PlayersMapPacks())))
			continue;
		if (category.minUserTier)
		{
			const int tier = s_userTiers[PrimaryController()].tier;
			if (!tier || tier > category.minUserTier)
				continue;
		}
		lua_pushnumber(s, (float)listed++);
		PushTable(s);
		SetNumber(LUI_luaVM, "index", i);
		SetLocalized(s, "name", category.name);
		SetString(LUI_luaVM, "ref", category.ref);
		const int lock = Playlist_GetCategoryLockState(controller, i);
		char text[0x400];
		SetLocalized(s, "description", CategoryDescription(i, lock, text));
		int players = 0;
		for (int p = 0; p < playlistCount; ++p)
			if (playlists[p].numEntries && playlists[p].category == i)
				players += Playlist_GetPlayerCount(p);
		SetNumber(s, "playerCount", players);
		SetIcon(LUI_luaVM, category.icon);
		SetBoolean(LUI_luaVM, "locked", lock != 0);
		SetString(LUI_luaVM, "filter", category.filter);
		const bool toStore = category.directToStoreIfMissingDlc && (category.dlc & ~PlayersMapPacks());
		SetBoolean(LUI_luaVM, "directtostore", toStore);
		if (toStore && category.dlcRequiredPopupTitle && category.dlcRequiredPopupDesc)
		{
			SetString(LUI_luaVM, "dlcRequiredPopupTitle", category.dlcRequiredPopupTitle);
			SetString(LUI_luaVM, "dlcRequiredPopupDesc", category.dlcRequiredPopupDesc);
		}
		SetBoolean(LUI_luaVM, "partyMissingDLC",
		           category.directToStoreIfMissingDlc && (category.dlc & ~Party_GetMapPacks(&g_partyData)));
		hksi_lua_pushlstring(s, "playlists", 9);
		PushTable(s);
		Playlist_PushPlaylists(i, s);
		lua_settable(s, -3);
		lua_settable(s, -3);
	}
}
#endif
