// enhanced/live/live_leaderboard_dw.cpp (P0190, B0234): leaderboards in Store Multiplayer. The Store left the original's
// file out: nothing is sent after a match, the menus' functions do nothing and the page is hidden, though the boards'
// definitions, the menus and the scripts that name the boards are all still there.
//
// After a match: the server tells a player's game to save its stats (the 'n' command, CG_DeployServerCommand), and that
// is when the original's rows were made too. The boards are the ones the game's script names, which the Store no longer
// passes on, so they are worked out here: they don't depend on the host's game. A row is made from the player's stats,
// what they were as the match started (the stable copy, which the Store still keeps) and the row before the match, so
// making it again later in the same match replaces it rather than adding twice.
//
// The rows are the player's own and are kept by the service in this DLL (local_leaderboards.cpp), which gives them to the
// online server when there is one. Nothing here waits for a network but the menus' reads, on a thread.
//
// In the menus, Engine's six functions are Lua now (the served script, enhanced/lui/lui_cod_fileio.cpp), over the one
// here, T6Leaderboard(what, ...).
#if defined(T6_STORE) && !defined(T6_STORE_ZM) && !defined(T6_STORE_SP)
#include "client/client.h"
#include "client_mp/party.h"
#include "ddl/ddl_state.h"
#include "enhanced/leaderboards.h"
#include "enhanced/local_service.h"
#include "live/live_stats_store.h"
#include "lui/hks.h"
#include "universal/q_shared.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using Leaderboards::Row;

typedef unsigned long DWORD;
extern "C" __declspec(dllimport) void *__stdcall CreateThread(void *, size_t, DWORD(__stdcall *)(void *), void *, DWORD,
                                                              DWORD *);
extern "C" __declspec(dllimport) int __stdcall CloseHandle(void *);

extern "C" unsigned int store_sessionModeFlags;  // 143ED9A14: 4 online, 8 private
enum GameTypeSettingsType
{
	GAMETYPE_SETTINGS_HARDCORE_MODE = 7,
};
unsigned int Com_GametypeSettings_GetUInt(GameTypeSettingsType setting);
void *DB_FindXAssetHeader(int type, const char *name, bool errorIfMissing, int waitTime);
const dvar_t *Dvar_FindVar(const char *dvarName);
const char *UI_SafeTranslateString(const char *reference);
extern PartyData_s g_lobbyData, g_partyData;
extern "C" int LiveFriends_List(unsigned long long *ids, int most);  // live_friends.cpp
void hksi_lua_pushlstring(lua_State *s, const char *text, size_t length);
extern lua_State *LUI_luaVM;
// 1406D4C90 (the name is made up): Engine.<name> = function
void LUI_CoD_RegisterEngineFunction(const char *name, int (*function)(lua_State *));

namespace
{
constexpr int assetLeaderboard = 43;

const LeaderboardDef *Definition(const char *name)
{
	const LeaderboardDef *def =
	    static_cast<const LeaderboardDef *>(DB_FindXAssetHeader(assetLeaderboard, name, false, 0));
	// a name the zones don't have gives the default board
	return def && def->name && !I_stricmp(def->name, name) ? def : nullptr;
}

int ReadStat(const char *path, unsigned char *buffer)
{
	char text[128];
	const char *part[8] = {text};
	int count = 1;
	I_strncpyz(text, path, sizeof(text));
	for (char *p = text; *p; ++p)
		if (*p == ' ')
		{
			*p = 0;
			if (p[1] && p[1] != ' ')
			{
				if (count == 8)
					return 0;
				part[count++] = p + 1;
			}
		}
	ddlState_t state{};
	if (!DDL_MoveTo(&s_playerStatsRootState, &state, count, part[0], part[1], part[2], part[3], part[4], part[5],
	                part[6], part[7]))
		return 0;
	// DDL_GetUInt, which the Store has its own of
	if (!DDL_IsStateReadyForIO(&state))
		return 0;
	const int size = state.member->size / state.member->arraySize;
	return state.absoluteOffset >= 0 && unsigned(size - 1) < 32
	           ? int(DDL_Buffer_ReadBits(buffer, state.absoluteOffset, size))
	           : 0;
}

// ---- after a match ----
constexpr int maxRows = 64;
struct Match
{
	int start[6];     // some of the stats it started with
	char boards[640];
	int count;
	unsigned board[maxRows];
	Row before[maxRows];  // each board's row before it
} s_match;

int DvarInt(const char *name)
{
	const dvar_t *dvar = Dvar_FindVar(name);
	return !dvar ? 0 : dvar->type == DVAR_TYPE_INT ? dvar->current.integer : atoi(dvar->current.string);
}

const Row &Before(unsigned board)
{
	for (int i = 0; i < s_match.count; ++i)
		if (s_match.board[i] == board)
			return s_match.before[i];
	Row &row = s_match.before[s_match.count];
	Leaderboards::OwnRow(board, row);
	s_match.board[s_match.count++] = board;
	return row;
}
}  // namespace

void LiveLeaderboard_UploadPlayerStats(ControllerIndex_t controllerIndex)
{
	const bool rankedMatch = (store_sessionModeFlags & 4) && !(store_sessionModeFlags & 8);
	if (!rankedMatch || DvarInt("bot_enemies") || !LiveStorage_StatsReadyToWrite(controllerIndex))
		return;
	Leaderboards::Stats stats;
	stats.read = ReadStat;
	stats.now = LiveStorage_GetStatsBufferWithCaller(controllerIndex, STATS_LOCATION_NORMAL, true);
	stats.start = LiveStorage_GetStatsBufferWithCaller(controllerIndex, STATS_LOCATION_STABLE, true);
	const char *info = cls.gameState.stringData + cls.gameState.stringOffsets[0];  // the server's settings
	char gametype[32], map[64], boards[sizeof(s_match.boards)];
	I_strncpyz(gametype, Info_ValueForKey(info, "g_gametype"), sizeof(gametype));
	I_strncpyz(map, Info_ValueForKey(info, "mapname"), sizeof(map));
	if (!stats.now || !stats.start ||
	    !Leaderboards::MatchBoards(gametype, map, Com_GametypeSettings_GetUInt(GAMETYPE_SETTINGS_HARDCORE_MODE) != 0,
	                               boards, sizeof(boards)))
		return;

	// another match, when the stats it started with are others
	static const char *const startPaths[6] = {
	    "playerstatslist time_played_total statvalue", "playerstatslist rankxp statvalue",
	    "playerstatslist score statvalue",             "playerstatslist kills statvalue",
	    "playerstatslist deaths statvalue",            "playerstatslist plevel statvalue"};
	int start[6];
	for (int i = 0; i < 6; ++i)
		start[i] = ReadStat(startPaths[i], stats.start);
	if (memcmp(start, s_match.start, sizeof(start)) || strcmp(boards, s_match.boards))
	{
		memcpy(s_match.start, start, sizeof(start));
		memcpy(s_match.boards, boards, sizeof(boards));
		s_match.count = 0;
	}

	const bool prestiged = stats.Value("playerstatslist plevel statvalue") != 0;
	static unsigned ids[maxRows];
	static Row rows[maxRows];
	int count = 0;
	for (char *name = boards, *next; *name; name = next)
	{
		next = strchr(name, ' ');
		*next++ = 0;
		const LeaderboardDef *def = Definition(name);
		for (int track = 0; def && track < Leaderboards::trackCount; ++track)
		{
			if (!(def->trackTypes & (1 << track)) || (Leaderboards::PrestigeTrack(track) && !prestiged))
				continue;
			const unsigned board = unsigned(def->id + track * Leaderboards::trackStep);
			if (count == maxRows || s_match.count == maxRows)
				break;
			if (Leaderboards::MakeRow(*def, stats, Before(board), rows[count]))
				ids[count++] = board;
		}
	}
	Leaderboards::KeepRows(ids, rows, count);
}

// ---- the menus ----
namespace
{
constexpr int maxShown = 1000;
enum Filter
{
	FILTER_ALL,
	FILTER_FRIENDS,
	FILTER_LOBBY,
};
// The page shows one board; the previews in the Barracks (RequestMultiLeaderboardData) up to five at once
enum
{
	GROUP_PAGE,
	GROUP_PREVIEWS,
	GROUPS,
	previewCount = 5,
	SLOTS = 1 + previewCount,
};
int First(int group) { return group == GROUP_PAGE ? 0 : 1; }
int Slots(int group) { return group == GROUP_PAGE ? 1 : previewCount; }

struct Read
{
	int group, filter;
	unsigned request;
	int userCount;
	unsigned long long users[128];  // whose rows to show; the player first
	struct Board
	{
		unsigned board;  // 0: none
		int count;       // rows, or -1 when it failed
		Row *rows;
	} boards[previewCount];
};

// Lua's thread has the boards and the shown rows; a read has its own memory until it is done
struct Slot
{
	LeaderboardDef def;
	bool open;
} s_slots[SLOTS];
Read *s_shown[GROUPS];
unsigned s_request[GROUPS];
Read *volatile s_done[GROUPS];

void Free(Read *read)
{
	if (!read)
		return;
	for (Read::Board &board : read->boards)
		LocalService::Free(board.rows);
	LocalService::Free(read);
}

void ReadOne(Read &read, Read::Board &board)
{
	board.rows = static_cast<Row *>(LocalService::Allocate(maxShown * sizeof(Row)));
	board.count = board.rows ? Leaderboards::ReadBoard(board.board, board.rows, maxShown) : -1;
	if (read.filter == FILTER_ALL)
		return;
	int kept = 0;
	for (int i = 0; i < board.count; ++i)
		for (int k = 0; k < read.userCount; ++k)
			if (board.rows[i].entity == read.users[k])
			{
				board.rows[kept] = board.rows[i];
				if (read.group == GROUP_PREVIEWS)
					board.rows[kept].rank = kept + 1;  // among them, as the original's
				++kept;
				break;
			}
	if (board.count > 0)
		board.count = kept;
}

DWORD __stdcall ReadThread(void *data)
{
	Read *read = static_cast<Read *>(data);
	for (Read::Board &board : read->boards)
		if (board.board)
			ReadOne(*read, board);
	Free(__atomic_exchange_n(&s_done[read->group], read, __ATOMIC_ACQ_REL));  // one that was never fetched
	return 0;
}

void AddParty(const PartyData_s &party, Read &read)
{
	for (const PartyMember &member : party.partyMembers)
		if (member.status > 1 && read.userCount < 128)
			read.users[read.userCount++] = member.player;
}

bool Request(int group, int filter)
{
	Read *read = static_cast<Read *>(LocalService::Allocate(sizeof(Read)));
	if (!read)
		return false;
	memset(read, 0, sizeof(*read));
	read->group = group;
	read->filter = filter;
	read->request = ++s_request[group];
	bool any = false;
	for (int i = 0; i < Slots(group); ++i)
		if (s_slots[First(group) + i].open)
			read->boards[i].board = unsigned(s_slots[First(group) + i].def.id), any = true;
	read->userCount = 1;
	read->users[0] = LocalService::AccountUserId();
	if (filter == FILTER_FRIENDS)
		read->userCount += LiveFriends_List(read->users + 1, 127);
	else if (filter == FILTER_LOBBY)
		AddParty(g_lobbyData.inParty ? g_lobbyData : g_partyData, *read);
	void *thread = any ? CreateThread(nullptr, 0, ReadThread, read, 0, nullptr) : nullptr;
	if (!thread)
	{
		Free(read);
		return false;
	}
	CloseHandle(thread);
	return true;
}

struct Text
{
	char text[1024];
	unsigned size;

	void Add(const char *value)
	{
		for (; *value && size < sizeof(text) - 2; ++value)
			text[size++] = *value == '\n' ? ' ' : *value;
		text[size++] = '\n';
		text[size] = 0;
	}
	void Add(int value)
	{
		char number[16];
		Com_sprintf(number, sizeof(number), "%d", value);
		Add(number);
	}
};

// Whether the read asked for last is done: nothing yet, or for each of the group's boards how many rows (-1: it failed)
// and which is the player's (0: none)
void Poll(int group, Text &out)
{
	Read *read = __atomic_exchange_n(&s_done[group], static_cast<Read *>(nullptr), __ATOMIC_ACQ_REL);
	if (!read)
		return;
	if (read->request != s_request[group])
	{
		Free(read);
		return;
	}
	Free(s_shown[group]);
	s_shown[group] = read;
	for (int i = 0; i < Slots(group); ++i)
	{
		const Read::Board &board = read->boards[i];
		int own = 0;
		for (int row = 0; row < board.count && !own; ++row)
			if (board.rows[row].entity == read->users[0])
				own = row + 1;
		out.Add(board.board ? board.count : -1);
		out.Add(own);
	}
}

void Headers(const Slot &slot, Text &out)
{
	for (int i = 0; slot.open && i < slot.def.columnCount; ++i)
		if (!slot.def.columns[i].hidden)
		{
			const char *name = slot.def.columns[i].localization;
			out.Add(name && *name ? UI_SafeTranslateString(name) : "");
		}
}

// A row: whose it is, then the columns. A level is "level:<rank>"
void ShowRow(int slot, int index, Text &out)
{
	const int group = slot ? GROUP_PREVIEWS : GROUP_PAGE;
	const LeaderboardDef &def = s_slots[slot].def;
	const Read *shown = s_shown[group];
	if (!s_slots[slot].open || !shown)
		return;
	const Read::Board &board = shown->boards[slot - First(group)];
	if (board.board != unsigned(def.id) || index < 1 || index > board.count)
		return;
	const Row &row = board.rows[index - 1];
	char text[64];
	Com_sprintf(text, sizeof(text), "%llu", row.entity);
	out.Add(text);
	for (int i = 0; const LbColumnDef *column = Leaderboards::ShownColumn(def, i); ++i)
	{
		Leaderboards::ColumnText(def, *column, row, text, sizeof(text));
		if (!strncmp(text, "level:", 6))
			Com_sprintf(text, sizeof(text), "level:%d", CL_GetRankForXp(atoi(text + 6)));
		out.Add(text);
	}
}

bool Open(Slot &slot, const char *name, const char *track)
{
	slot.open = false;
	const LeaderboardDef *def = Definition(name);
	for (int i = 0; def && i < Leaderboards::trackCount; ++i)
		if (!I_stricmp(track, Leaderboards::trackNames[i]) && (def->trackTypes & (1 << i)))
		{
			slot.def = *def;
			slot.def.id += i * Leaderboards::trackStep;
			slot.open = true;
		}
	return slot.open;
}

// Engine.T6Leaderboard(what, n, ...), whose answer is lines. n is a slot (0: the page's board, 1 to 5: a preview) or,
// to request and poll, a group (0: the page, 1: the previews).
//   ("load", slot, board, track), ("request", group, filter), ("poll", group), ("headers", slot),
//   ("columns", slot): the names of a row's columns, ("row", slot, index)
int T6Leaderboard(lua_State *luaVM)
{
	const char *what = lua_tostring(luaVM, 1);
	const int n = lua_tointeger(luaVM, 2);
	static Text out;
	out.text[0] = 0, out.size = 0;
	if (!what || n < 0 || n >= SLOTS)
		what = "";
	if (!strcmp(what, "load"))
	{
		const char *name = lua_tostring(luaVM, 3), *track = lua_tostring(luaVM, 4);
		s_slots[n].open = false;
		if (name && track && Open(s_slots[n], name, track))
			out.Add(1);
	}
	else if (!strcmp(what, "request"))
	{
		if (n < GROUPS && Request(n, lua_tointeger(luaVM, 3)))
			out.Add(1);
	}
	else if (!strcmp(what, "poll"))
	{
		if (n < GROUPS)
			Poll(n, out);
	}
	else if (!strcmp(what, "headers"))
		Headers(s_slots[n], out);
	else if (!strcmp(what, "columns"))
		for (int i = 0; const LbColumnDef *column =
		                    s_slots[n].open ? Leaderboards::ShownColumn(s_slots[n].def, i) : nullptr;
		     ++i)
			out.Add(column->name);
	else if (!strcmp(what, "row"))
		ShowRow(n, lua_tointeger(luaVM, 3), out);
	hksi_lua_pushlstring(luaVM, out.text, out.size);
	return 1;
}
}  // namespace

// As the served script is loaded, which is once for each start of the menus
void LiveLeaderboard_RegisterLua()
{
	for (Slot &slot : s_slots)
		slot.open = false;
	if (LUI_luaVM)
		LUI_CoD_RegisterEngineFunction("T6Leaderboard", T6Leaderboard);
}
#endif
