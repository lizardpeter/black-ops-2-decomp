"""P0190: the leaderboards of Store Multiplayer (B0234): the rules of the boards' definitions
(enhanced/live/leaderboard_rows.cpp), built for the host, and the menus' functions in the served Lua, run by Lua 5.1.

The definitions here are the game's own (patch_mp.ff), a board of each kind:
- LB_MP_GB_SCORE, a combined one: sums, a rating, games played, the score a minute worked out with the row before;
- LB_MP_GB_XPMAXPERGAME, a best one: written only when the match is better than the row;
- LB_MP_GB_KDRATIO, rated by one column against another; LB_MP_GB_WINS, whose expression divides by the losses.
"""
import ctypes as C
import shutil
import subprocess
import tempfile
from pathlib import Path

import test_lui_cod_fileio as lf
import test_lui_options as options

BUILDS = ["t6mp_msstore"]
PATCH = "P0190"
ROOT = Path(__file__).resolve().parents[2]

ACCURACY, RATIO, GAMES, NAME, RATING, RANK = range(0xFFFA, 0x10000)
ADD, REPLACE = 2, 3
STAT, DELTA = "playerstatslist {} statvalue", "#delta playerstatslist {} statvalue"
PRESTIGE = ("Prestige Level", 0, 0, True, STAT.format("plevel"), 3, 0, REPLACE, "", 0, 0)
XP = ("Total XP", 1, 1, True, STAT.format("rankxp"), 2, 0, REPLACE, "", 0, 0)
PER_MINUTE = ("#calc( max( 0, (lbGetDeltaStat(playerstatslist, score, statvalue) + lbGetCache({})) / (max( 120, "
              "lbGetDeltaStat(playerstatslist, time_played_total, statvalue) ) + lbGetCache(3)) ) * 60 )")


def stat(name, column, path, kind=0, agg=ADD, hidden=False, index=None, precision=0, x=0, y=0):
    return (name, column, column if index is None and column < 10 else -1 if index is None else index, hidden, path, kind,
            precision, agg, "", x, y)


RANKED = [("Rank", RANK, -1, False, "", 0, 0, REPLACE, "", 0, 0), PRESTIGE, XP,
          ("Gamertag", NAME, -1, False, "", 0, 0, REPLACE, "", 0, 0)]
# id, update type, tracks, columns
SCORE = (30000, 2, 7, RANKED + [
    stat("Score", RATING, DELTA.format("score")),
    stat("Score Per Minute", 2, PER_MINUTE.format(65534), agg=REPLACE),
    stat("Games Played", GAMES, "1", index=4),
    stat("Time Played", 3, "#calc( max( 120, lbGetDeltaStat(playerstatslist, time_played_total, statvalue) ) )", 1)])
BEST = (30007, 1, 66, [stat("Max XP in 1 Game", RATING, DELTA.format("rankxp"), agg=REPLACE, hidden=True),
                       stat("Kills", 0, DELTA.format("kills"), agg=REPLACE)])
RATED = (30001, 2, 7, RANKED + [
    stat("Kill/Death Ratio", ACCURACY, "1000", precision=3, x=2, y=3),
    stat("Kills", 2, DELTA.format("kills")), stat("Deaths", 3, DELTA.format("deaths")),
    stat("Shown Ratio", RATIO, "1000", precision=3, x=2, y=3)])
WINS = (30003, 2, 7, RANKED + [
    stat("Ratio", RATING, "#calc( max( 0, (lbGetDeltaStat(playerstatslist, wins, statvalue) + lbGetCache(2)) / "
                          "(lbGetDeltaStat(playerstatslist, losses, statvalue) + lbGetCache(3)) ) * 100 )", agg=REPLACE),
    stat("Wins", 2, DELTA.format("wins")), stat("Losses", 3, DELTA.format("losses"))])
PARTY = (30019, 2, 7, RANKED + [stat("Points", RATING, "#calc(lbGetSBStat( POINTS ))", agg=REPLACE)])


class Column(C.Structure):
    _fields_ = [("name", C.c_char_p), ("colId", C.c_int), ("index", C.c_int), ("hidden", C.c_bool),
                ("stat", C.c_char_p), ("type", C.c_int), ("precision", C.c_int), ("agg", C.c_int),
                ("localization", C.c_char_p), ("x", C.c_int), ("y", C.c_int)]


class Def(C.Structure):
    _fields_ = [("name", C.c_char_p), ("id", C.c_int), ("columnCount", C.c_int), ("dwColumnCount", C.c_int),
                ("xp", C.c_int), ("prestige", C.c_int), ("columns", C.POINTER(Column)), ("update", C.c_int),
                ("tracks", C.c_int)]


class Row(C.Structure):
    _fields_ = [("entity", C.c_ulonglong), ("rating", C.c_longlong), ("rank", C.c_ulonglong),
                ("columns", C.c_int * 10), ("name", C.c_char * 32)]


READ = C.CFUNCTYPE(C.c_int, C.c_char_p, C.c_void_p)
SHIM = r"""
#include "enhanced/leaderboards.h"
using namespace Leaderboards;
extern "C" bool make(const LeaderboardDef *def, int (*read)(const char *, unsigned char *), const Row *before, Row *row)
{
	return MakeRow(*def, Stats{read, (unsigned char *)1, (unsigned char *)2}, *before, *row);
}
extern "C" const char *shown(const LeaderboardDef *def, int i, const Row *row, char *out, unsigned size)
{
	const LbColumnDef *column = ShownColumn(*def, i);
	if (column)
		ColumnText(*def, *column, *row, out, size);
	return column ? column->name : nullptr;
}
extern "C" bool boards(const char *type, const char *map, bool hard, char *out, unsigned size)
{
	return MatchBoards(type, map, hard, out, size);
}
"""
built = {}


def library():
    if "lib" not in built:
        built["tmp"] = tmp = tempfile.TemporaryDirectory()
        shim, so = Path(tmp.name) / "shim.cpp", Path(tmp.name) / "rows.so"
        shim.write_text(SHIM)
        subprocess.run(["clang++", "-std=c++17", "-O1", "-fPIC", "-shared", "-DT6_HOST_TEST", "-Wall", "-Werror",
                        f"-I{ROOT / 'include'}", str(shim), str(ROOT / "enhanced/live/leaderboard_rows.cpp"), "-o",
                        str(so)], check=True)
        lib = built["lib"] = C.CDLL(str(so))
        lib.shown.restype = C.c_char_p
        lib.make.restype = lib.boards.restype = C.c_bool
    return built["lib"]


def definition(board):
    number, update, tracks, columns = board
    encoded = [tuple(v.encode() if isinstance(v, str) else v for v in c) for c in columns]
    return Def(b"LB", number, len(columns), 0, -1, -1, (Column * len(columns))(*encoded), update, tracks)


def make(board, start, now, before=None):
    @READ
    def read(path, buffer):
        parts = path.decode().split(" ")
        assert parts[0] == "playerstatslist" and parts[2] == "statvalue", path
        return (now if buffer == 1 else start).get(parts[1], 0)
    row, old, d = Row(), before or Row(), definition(board)
    return library().make(C.byref(d), read, C.byref(old), C.byref(row)), row


def texts(board, row):
    d, out, result, i = definition(board), C.create_string_buffer(64), {}, 0
    while (name := library().shown(C.byref(d), i, C.byref(row), out, 64)) is not None:
        result[name.decode()] = out.value.decode()
        i += 1
    return result


def check_a_match_is_added_once(ctx):
    start = {"score": 5000, "time_played_total": 9000, "rankxp": 70000, "plevel": 1}
    now = dict(start, score=5900, time_played_total=9600, rankxp=71000)
    ok, first = make(SCORE, start, now)
    assert ok and first.rating == 900 and list(first.columns[:5]) == [1, 71000, 90, 600, 1], list(first.columns)
    # saved again in the same match, from the row before it: the same row
    assert bytes(make(SCORE, start, now)[1]) == bytes(first)
    # the next match: 300 more in 60 seconds, which count as 120
    later = dict(now, score=6200, time_played_total=9660)
    ok, second = make(SCORE, now, later, first)
    assert ok and second.rating == 1200 and list(second.columns[:5]) == [1, 71000, 100, 720, 2], list(second.columns)


def check_best_match_only(ctx):
    ok, first = make(BEST, {"rankxp": 100}, {"rankxp": 600, "kills": 7})
    assert ok and (first.rating, first.columns[0]) == (500, 7)
    assert not make(BEST, {"rankxp": 600}, {"rankxp": 1100, "kills": 9}, first)[0]  # as good isn't better
    ok, better = make(BEST, {"rankxp": 600}, {"rankxp": 1101, "kills": 9}, first)
    assert ok and (better.rating, better.columns[0]) == (501, 9)
    assert not make(BEST, {"rankxp": 100}, {"rankxp": 100})[0]


def check_ratios(ctx):
    ok, row = make(RATED, {}, {"kills": 3, "deaths": 1})
    assert ok and row.rating == 750 and list(row.columns[2:4]) == [3, 1]
    assert make(RATED, {}, {"kills": 1})[1].rating == 500  # no deaths count as one
    assert make(RATED, {}, {})[1].rating == 0
    assert make(WINS, {}, {"wins": 3, "losses": 2})[1].rating == 150
    assert make(WINS, {}, {"wins": 3})[1].rating == 300
    # the party games' boards need a column of the scoreboard, which isn't read: nothing is written
    assert not make(PARTY, {}, {"score": 5})[0]


def check_what_is_shown(ctx):
    _, row = make(SCORE, {}, {"score": 900, "time_played_total": 4000, "rankxp": 71000, "plevel": 2})
    row.rank, row.name = 12, b"Alpha"
    assert texts(SCORE, row) == {"Rank": "12", "Prestige Level": "prestige:2", "Total XP": "level:71000",
                                 "Gamertag": "Alpha", "Score": "900", "Score Per Minute": "13", "Games Played": "1",
                                 "Time Played": "time:4000"}
    _, row = make(RATED, {}, {"kills": 5, "deaths": 2})
    shown = texts(RATED, row)
    assert (shown["Kill/Death Ratio"], shown["Shown Ratio"]) == ("0.714", "2.500"), shown


def check_the_script_names_the_boards(ctx):
    def boards(*args):
        out = C.create_string_buffer(640)
        return out.value.decode().split() if library().boards(*args, out, 640) else None
    every = ["LB_MP_GB_" + n for n in ("XPPRESTIGE SCORE KDRATIO KILLS WINS DEATHS XPMAXPERGAME TACTICALINSERTS "
                                      "TACTICALINSERTSKILLS PRESTIGEXP HEADSHOTS WEAPONS_PRIMARY WEAPONS_SECONDARY").split()]
    assert boards(b"tdm", b"mp_la", False) == every + ["LB_MP_GB_SCOREPERMINUTE", "LB_MP_GM_tdm", "LB_MP_GM_tdm_EXT",
                                                       "LB_MP_MAP_la"]
    assert boards(b"sd", b"mp_raid", True)[-5:] == ["LB_MP_GM_sd", "LB_MP_GM_sd_EXT", "LB_MP_GM_sd_HC",
                                                    "LB_MP_GM_sd_EXT_HC", "LB_MP_MAP_raid"]
    assert "LB_MP_GB_SCOREPERMINUTE" not in boards(b"gun", b"mp_la", False)
    assert boards(b"", b"mp_la", False) is None and boards(b"tdm", b"", False) is None
    assert boards(b"tdm", b"mp_" + b"x" * 400, False) is None


HARNESS = r"""
local log, timers, events = {}, {}, {}
local unpack = unpack or table.unpack
setmetatable(_G, { __index = function() end })
CoD, UIExpression, LUI = {}, {}, { roots = {} }
require = function() end
Engine = setmetatable({}, { __index = function(_, name) return function() return "engine " .. name end end })
Engine.Localize = function(name) return ({ MENU_DAYS_ABBREVIATION = "d", MENU_HOURS_ABBREVIATION = "h",
  MENU_MINUTES_ABBREVIATION = "m", MENU_SECONDS_ABBREVIATION = "s" })[name] or name end
UIExpression.TableLookup = function(_, file, column, value, wanted)
  return file:match("([%a]+)%.csv") .. "/" .. value .. "/" .. wanted
end
LUI.UITimer = { new = function(interval, name)
  local timer = { handlers = {}, name = name }
  function timer:registerEventHandler(event, f) self.handlers[event] = f end
  function timer:close() self.closed = true end
  return timer
end }
LUI.roots.UIRoot0 = {}  -- the HUD's, which a match leaves behind: a timer put there would never fire
LUI.roots.UIRootFull = { addElement = function(_, timer) timers[#timers + 1] = timer end,
                         processEvent = function(_, event) events[#events + 1] = event end }
local answers = {}
if not %NONE% then
  Engine.T6Leaderboard = function(what, ...)
    local key = table.concat({ what, ... }, " ")
    log[#log + 1] = key
    return answers[key] or ""
  end
end
assert(loadstring(%SCRIPT%, "@ffotdmp.lua"))()
local function tick() for _, t in ipairs(timers) do if not t.closed then t.handlers[t.name]() end end end
%BODY%
"""


def run(script, body, none=False):
    lua = shutil.which("lua5.1") or shutil.which("lua")
    assert lua, "lua5.1 is needed (apt install lua5.1)"
    code = HARNESS.replace("%NONE%", str(none).lower()).replace("%SCRIPT%", "[==[" + script + "]==]").replace(
        "%BODY%", body)
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "harness.lua"
        path.write_text(code)
        out = subprocess.run([lua, str(path)], capture_output=True, text=True, timeout=60)
    assert out.returncode == 0, out.stderr


def served(ctx):
    ctx.imports(lf.IMPORTS)
    return options.served(ctx)[1]


def check_the_page(ctx):
    run(served(ctx), r"""
assert(Engine.IsLeaderboardHidden("LB_MP_GB_SCORE") == false)
Engine.LoadLeaderboard("LB_MP_GB_SCORE", "TRK_WEEKLY")
assert(log[1] == "load 0 LB_MP_GB_SCORE TRK_WEEKLY")
answers["request 0 1"] = "1\n"
Engine.RequestLeaderboardData(0, 1)
tick() tick()
assert(#events == 0)                                  -- not answered yet
answers["poll 0"] = "3\n2\n"
tick()
local e = events[1]
assert(e.name == "leaderboardlist_update" and e.error == false and e.totalresults == 3 and e.pivot == 2 and
       e.controller == 0)
tick()
assert(#events == 1 and timers[1].closed)             -- told once
answers["headers 0"] = "Position\nName\nScore\n"
local h = Engine.GetLeaderboardHeaders(0).lbheaders
assert(h.count == 4 and h[2] == "Name")
answers["row 0 2"] = "76561\n2\nprestige:3\nlevel:26\nAlpha\n900\ntime:3725\n\n"
local r = Engine.GetLeaderboardRow(0, 2).lbrow
assert(r.xuid == "76561" and r.prestige == 3 and r[1] == "2" and r[2] == "rankIconTable/26/4" and
       r[3] == "rankTable/26/14" and r[4] == "Alpha" and r[5] == "900" and r[6] == "01h 02m" and r[7] == "")
assert(Engine.GetLeaderboardRow(0, 4) == nil)
for seconds, text in pairs({ ["0"] = "0.00s", ["59"] = "59.00s", ["61"] = "01m 01s", ["3600"] = "01h 00m",
                             ["93784"] = "1d 02h 03m" }) do
  answers["row 0 9"] = "1\ntime:" .. seconds .. "\n"
  assert(Engine.GetLeaderboardRow(0, 9).lbrow[1] == text, text)
end
-- a second request takes the first one's place; one that fails says so
answers["poll 0"] = nil
Engine.RequestLeaderboardData(0, 1) Engine.RequestLeaderboardData(0, 1)
answers["poll 0"] = "-1\n0\n"
tick()
assert(#events == 2 and events[2].error == true)
answers["request 0 0"] = nil
Engine.RequestLeaderboardData(0)
tick()
assert(#events == 3 and events[3].error == true)
""")


def check_the_previews(ctx):
    run(served(ctx), r"""
answers["request 1 1"] = "1\n"
Engine.RequestMultiLeaderboardData(0, nil, nil, { { lbDef = "A", lbFilter = "TRK_ALLTIME" }, { lbDef = "B", lbFilter = "TRK_ALLTIME" } })
answers["poll 1"] = "5\n5\n0\n0\n-1\n0\n-1\n0\n-1\n0\n"
answers["columns 1"] = "Rank\nGamertag\n"
for i = 1, 5 do answers["row 1 " .. i] = "id" .. i .. "\n" .. i .. "\nname" .. i .. "\n" end
tick()
local e = events[1]
assert(e.name == "multi_read_update" and e.error == false and #e.leaderboards == 1)
local b = e.leaderboards[1]
assert(b.def == "A" and b.userrank == 5 and b.numranks == 5 and #b.lbrows == 3 and b.lbrows[1].xuid == "id3" and
       b.lbrows[3][2] == "name5" and b.lbrowheaders.count == 2 and b.lbrowheaders[2] == "Gamertag")
answers["poll 1"] = "0\n0\n-1\n0\n-1\n0\n-1\n0\n-1\n0\n"
Engine.RequestMultiLeaderboardData(0, nil, nil, { { lbDef = "A", lbFilter = "TRK_ALLTIME" } })
tick()
assert(events[2].error == true)
""")


def check_menus_without_the_function(ctx):
    run(served(ctx), 'assert(rawget(Engine, "LoadLeaderboard") == nil)', none=True)


CHECKS = [check_a_match_is_added_once, check_best_match_only, check_ratios, check_what_is_shown,
          check_the_script_names_the_boards, check_the_page, check_the_previews, check_menus_without_the_function]
