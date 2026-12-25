// include/enhanced/leaderboards.h (P0190): the menus' leaderboards. The boards' definitions are the game's own assets
// (leaderboarddef, patch_mp.ff); enhanced/live/leaderboard_rows.cpp has their rules, live_leaderboard_dw.cpp the game's
// side of them.
#pragma once

struct LbColumnDef
{
	const char *name;
	int colId;       // the column's number, or one of the LBCOL_ below
	int dwColIndex;  // where the row keeps it, -1 for nowhere
	bool hidden;
	const char *statName;  // where its value comes from: "#delta <path>", "#calc <expression>", "<path>" or a number
	int type;              // LbColType
	int precision;
	int agg;  // LbAggType
	const char *localization;
	int uiCalColX, uiCalColY;
};

struct LeaderboardDef
{
	const char *name;
	int id;
	int columnCount;
	int dwColumnCount;
	int xpColId, prestigeColId;
	LbColumnDef *columns;
	int updateType;  // LbUpdateType
	int trackTypes;  // a bit for each track
};
#if __SIZEOF_POINTER__ == 8
static_assert(sizeof(LbColumnDef) == 0x40 && sizeof(LeaderboardDef) == 0x30);
#endif

namespace Leaderboards
{
enum : int
{
	LBCOL_ACCURACY = 0xFFFA,  // the rating is X / (X + Y), times statName
	LBCOL_RATIO = 0xFFFB,     // shown, not kept: X / Y, times statName
	LBCOL_GAMES = 0xFFFC,     // games played: a kept column
	LBCOL_NAME = 0xFFFD,
	LBCOL_RATING = 0xFFFE,
	LBCOL_RANK = 0xFFFF,
};

// The tracks: a board's row for track t is on board id + t * 1000. The names are the menus'.
constexpr int trackCount = 8, trackStep = 1000;
constexpr unsigned firstBoard = 30000;  // of Multiplayer's
extern const char *const trackNames[trackCount];
bool PrestigeTrack(int track);  // only for players who have prestiged

constexpr int columnCount = 10;
struct Row
{
	unsigned long long entity;
	long long rating;
	unsigned long long rank;  // 0: none
	int columns[columnCount];
	char name[32];
};

// The player's stats, by a definition's path ("playerstatslist kills statvalue")
struct Stats
{
	int (*read)(const char *path, unsigned char *buffer);
	unsigned char *now, *start;  // as they are, and as the match started

	int Value(const char *path) const { return read(path, now); }
	int Delta(const char *path) const { return read(path, now) - read(path, start); }
};

// The row to keep after a match, from the one kept before it (all zeros when there was none). False when the board
// keeps nothing of this match, or its definition can't be followed.
bool MakeRow(const LeaderboardDef &def, const Stats &stats, const Row &before, Row &row);

// What the menus show. A definition's columns in the menus' order (hidden ones only for level and prestige), and one's
// text: a number, a name, or what the menus' Lua words itself: "time:<seconds>", "level:<xp>", "prestige:<number>"
const LbColumnDef *ShownColumn(const LeaderboardDef &def, int index);
void ColumnText(const LeaderboardDef &def, const LbColumnDef &column, const Row &row, char *out, unsigned size);

// The boards a match of this game type and map counts for (maps/mp/gametypes/_globallogic's precache_mp_leaderboards),
// each with a space after it
bool MatchBoards(const char *gametype, const char *map, bool hardcore, char *out, unsigned size);

// Whether a row written then (Unix time) no longer counts at the time now: a weekly, monthly or daily track starts again
// each Monday, on the first of the month and each day, UTC. Only the game's own boards have tracks. Demonware did this
// on its side.
bool PeriodOver(unsigned board, unsigned long long written, unsigned long long now);

// The player's own rows, kept on this PC (enhanced/demonware/local_leaderboards.cpp): false when there is none
bool OwnRow(unsigned board, Row &row);
bool KeepRows(const unsigned *boards, const Row *rows, int count);
// A board from the first rank, best first: everyone's with an online server, which can take a while to answer, or else
// the player's own. How many rows there are, or -1.
int ReadBoard(unsigned board, Row *rows, int most);
}  // namespace Leaderboards
