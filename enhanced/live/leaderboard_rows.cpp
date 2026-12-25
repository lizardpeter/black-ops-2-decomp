// enhanced/live/leaderboard_rows.cpp (P0190, B0234): the rules of the leaderboards' definitions. The Store left out
// live_leaderboard_dw.cpp; this follows the server's (MakeRow 00690DA0, CombineUpdate 00691180, RankUpdate 006910C0,
// ColumnIDToValue 00690CA0) and, for what the menus show, the Xbox 360 client's.
//
// Two things are simpler. The original wrote a row for each way to merge and left the merging to Demonware for boards
// of the normal kind; here every row is merged before it is written, as it did for the combined ones. And "#calc" went
// through the menus' expression evaluator; the few functions the definitions use are read here.
#include "enhanced/leaderboards.h"

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef T6_HOST_TEST
#define Com_sprintf snprintf
#else
#include "universal/q_shared.h"
#endif

namespace Leaderboards
{
const char *const trackNames[trackCount] = {"TRK_ALLTIME",          "TRK_WEEKLY",           "TRK_MONTHLY",
                                            "TRK_PRESTIGE_ALLTIME", "TRK_PRESTIGE_WEEKLY",  "TRK_PRESTIGE_MONTHLY",
                                            "TRK_DAILY",            "TRK_PRESTIGE_DAILY"};

bool PrestigeTrack(int track) { return (track >= 3 && track <= 5) || track == 7; }

namespace
{
enum
{
	LBAGG_TYPE_MIN = 0,
	LBAGG_TYPE_MAX = 1,
	LBAGG_TYPE_ADD = 2,
	LBUPDATE_TYPE_RANK = 1,
	LBCOL_TYPE_TIME = 1,
	LBCOL_TYPE_LEVELXP = 2,
	LBCOL_TYPE_PRESTIGE = 3,
	LBCOL_TYPE_PERCENT = 5,
	LBCOL_TYPE_TIME_FULL = 6,
};

bool Kept(int index) { return index >= 0 && index < columnCount; }

long long Value(const LeaderboardDef &def, const Row &row, int id)
{
	if (id == LBCOL_RATING)
		return row.rating;
	if (id == LBCOL_GAMES)
	{
		for (int i = 0; i < def.columnCount; ++i)
			if (def.columns[i].colId == LBCOL_GAMES)
				return Kept(def.columns[i].dwColIndex) ? row.columns[def.columns[i].dwColIndex] : 0;
		return 0;
	}
	return Kept(id) ? row.columns[id] : 0;
}

// A "#calc" expression: + - * / of numbers, parentheses, max(a, b), lbGetStat(path), lbGetDeltaStat(path), with the
// path's parts apart by commas, and lbGetCache(column), the row before the match. A division by zero gives the
// dividend: someone who never lost is ranked as if after one loss.
struct Expression
{
	const char *p;
	const LeaderboardDef &def;
	const Stats &stats;
	const Row &before;
	bool ok = true;
	int depth = 0;

	bool Eat(char c)
	{
		while (isspace(static_cast<unsigned char>(*p)))
			++p;
		if (*p != c)
			return false;
		++p;
		return true;
	}
	void Expect(char c) { ok = Eat(c) && ok; }

	double Sum()
	{
		double value = Product();
		while (ok)
		{
			if (Eat('+'))
				value += Product();
			else if (Eat('-'))
				value -= Product();
			else
				break;
		}
		return value;
	}
	double Product()
	{
		double value = Term();
		while (ok)
		{
			if (Eat('*'))
				value *= Term();
			else if (Eat('/'))
			{
				const double by = Term();
				value /= by != 0 ? by : 1;
			}
			else
				break;
		}
		return value;
	}
	double Term()
	{
		if (!ok || ++depth > 16)
		{
			ok = false;
			return 0;
		}
		double value = 0;
		if (Eat('('))
		{
			value = Sum();
			Expect(')');
		}
		else if (isdigit(static_cast<unsigned char>(*p)))
		{
			while (isdigit(static_cast<unsigned char>(*p)))
				value = value * 10 + (*p++ - '0');
		}
		else
			value = Call();
		--depth;
		return value;
	}
	double Call()
	{
		char name[32];
		unsigned n = 0;
		while (isalnum(static_cast<unsigned char>(*p)) && n < sizeof(name) - 1)
			name[n++] = *p++;
		name[n] = 0;
		Expect('(');
		double value = 0;
		if (!strcmp(name, "max"))
		{
			value = Sum();
			Expect(',');
			const double other = Sum();
			value = other > value ? other : value;
		}
		else if (!strcmp(name, "lbGetCache"))
			value = double(Value(def, before, int(Sum())));
		else if (!strcmp(name, "lbGetStat") || !strcmp(name, "lbGetDeltaStat"))
		{
			char path[128];
			unsigned length = 0;
			for (; *p && *p != ')' && length < sizeof(path) - 1; ++p)
				if (*p == ',')
					path[length++] = ' ';
				else if (!isspace(static_cast<unsigned char>(*p)))
					path[length++] = *p;
			path[length] = 0;
			value = name[5] == 'D' ? stats.Delta(path) : stats.Value(path);
		}
		else
			ok = false;  // lbGetSBStat, a column of the party games' scoreboard (B0291)
		Expect(')');
		return value;
	}
};

long long Whole(double value)
{
	return value >= 9e18 ? LLONG_MAX : value <= -9e18 ? LLONG_MIN : static_cast<long long>(value);
}

int Column(long long value) { return value > INT_MAX ? INT_MAX : value < INT_MIN ? INT_MIN : int(value); }

bool Current(const LeaderboardDef &def, const char *from, const Stats &stats, const Row &before, long long &value)
{
	if (!strncmp(from, "#delta", 6))
	{
		for (from += 6; isspace(static_cast<unsigned char>(*from));)
			++from;
		value = stats.Delta(from);
	}
	else if (!strncmp(from, "#calc", 5))
	{
		Expression e{from + 5, def, stats, before};
		value = Whole(e.Sum());
		e.Eat(' ');
		return e.ok && !*e.p;
	}
	else
		value = stats.Value(from);
	return true;
}

long long Merge(int how, long long before, long long value)
{
	switch (how)
	{
	case LBAGG_TYPE_MIN: return value < before ? value : before;
	case LBAGG_TYPE_MAX: return value > before ? value : before;
	case LBAGG_TYPE_ADD: return value + before;
	default: return value;
	}
}
}  // namespace

bool MakeRow(const LeaderboardDef &def, const Stats &stats, const Row &before, Row &row)
{
	row = before;
	bool rated = false;
	const LbColumnDef *accuracy = nullptr;
	for (int i = 0; i < def.columnCount; ++i)
	{
		const LbColumnDef &column = def.columns[i];
		if (column.colId == LBCOL_ACCURACY)
			accuracy = &column;
		if (column.colId == LBCOL_ACCURACY || column.colId == LBCOL_RATIO || column.colId == LBCOL_NAME ||
		    column.colId == LBCOL_RANK || !column.statName || !*column.statName)
			continue;
		long long value;
		if (column.colId == LBCOL_GAMES)
			value = atoi(column.statName);
		else if (!Current(def, column.statName, stats, before, value))
			return false;
		if (column.colId == LBCOL_RATING)
		{
			row.rating = Merge(column.agg, before.rating, value);
			rated = true;
		}
		else if (Kept(column.dwColIndex))
			row.columns[column.dwColIndex] = Column(Merge(column.agg, before.columns[column.dwColIndex], value));
	}
	if (accuracy)
	{
		const double x = double(Value(def, row, accuracy->uiCalColX)), y = double(Value(def, row, accuracy->uiCalColY));
		row.rating = Whole(x / (x + (y != 0 ? y : 1)) * atoi(accuracy->statName));
		rated = true;
	}
	return rated && (def.updateType != LBUPDATE_TYPE_RANK || row.rating > before.rating);
}

const LbColumnDef *ShownColumn(const LeaderboardDef &def, int index)
{
	for (int i = 0; i < def.columnCount; ++i)
	{
		const LbColumnDef &column = def.columns[i];
		if ((!column.hidden || column.type == LBCOL_TYPE_LEVELXP || column.type == LBCOL_TYPE_PRESTIGE) && !index--)
			return &column;
	}
	return nullptr;
}

void ColumnText(const LeaderboardDef &def, const LbColumnDef &column, const Row &row, char *out, unsigned size)
{
	if (column.colId == LBCOL_NAME)
	{
		Com_sprintf(out, size, "%s", row.name);
		return;
	}
	if (column.colId == LBCOL_RANK)
	{
		Com_sprintf(out, size, "%llu", row.rank);
		return;
	}
	long long value;
	if (column.colId == LBCOL_RATIO)
	{
		const long long by = Value(def, row, column.uiCalColY);
		value = Whole(double(Value(def, row, column.uiCalColX)) / double(by ? by : 1) * atoi(column.statName));
	}
	else if (column.colId == LBCOL_RATING || column.colId == LBCOL_ACCURACY)
		value = row.rating;
	else
		value = Kept(column.dwColIndex) ? row.columns[column.dwColIndex] : 0;
	switch (column.type)
	{
	case LBCOL_TYPE_LEVELXP: Com_sprintf(out, size, "level:%lld", value); return;
	case LBCOL_TYPE_PRESTIGE: Com_sprintf(out, size, "prestige:%lld", value); return;
	case LBCOL_TYPE_TIME:
	case LBCOL_TYPE_TIME_FULL:
		Com_sprintf(out, size, "time:%lld", value < 0 ? -value : value);
		return;
	}
	double scale = 1;
	for (int i = 0; i < column.precision && i < 9; ++i)
		scale *= 10;
	if (scale != 1)
		Com_sprintf(out, size, "%.*f", column.precision < 9 ? column.precision : 9, double(value) / scale);
	else
		Com_sprintf(out, size, "%lld", value);
	const size_t length = strlen(out);
	if (column.type == LBCOL_TYPE_PERCENT && length + 1 < size)
		out[length] = '%', out[length + 1] = 0;
}

bool MatchBoards(const char *gametype, const char *map, bool hardcore, char *out, unsigned size)
{
	if (!*gametype || strncmp(map, "mp_", 3))
		return false;
	const bool party = !strcmp(gametype, "gun") || !strcmp(gametype, "oic") || !strcmp(gametype, "shrp") ||
	                   !strcmp(gametype, "sas");
	map += 3;
	char hard[96] = "";
	if (hardcore)
		Com_sprintf(hard, sizeof(hard), "LB_MP_GM_%s_HC LB_MP_GM_%s_EXT_HC ", gametype, gametype);
	const int length = Com_sprintf(
	    out, size,
	    "LB_MP_GB_XPPRESTIGE LB_MP_GB_SCORE LB_MP_GB_KDRATIO LB_MP_GB_KILLS LB_MP_GB_WINS LB_MP_GB_DEATHS "
	    "LB_MP_GB_XPMAXPERGAME LB_MP_GB_TACTICALINSERTS LB_MP_GB_TACTICALINSERTSKILLS LB_MP_GB_PRESTIGEXP "
	    "LB_MP_GB_HEADSHOTS LB_MP_GB_WEAPONS_PRIMARY LB_MP_GB_WEAPONS_SECONDARY %sLB_MP_GM_%s LB_MP_GM_%s_EXT %s"
	    "LB_MP_MAP_%s ",
	    party ? "" : "LB_MP_GB_SCOREPERMINUTE ", gametype, gametype, hard, map);
	return length > 0 && strlen(out) + 1 < size;  // one that doesn't fit is cut
}
}  // namespace Leaderboards
