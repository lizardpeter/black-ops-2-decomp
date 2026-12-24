"""ui/ui_playlists.cpp, Store MP: which entry of a playlist is played next, and the rules' buffer."""
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from harness import OBJECTS
from test_bg_unlockables import S
from test_live_small import DVARS_MADE
from test_live_stats_store import also, bools, dvars, returns, stat

PLAYLISTS, ENTRIES, DEFAULT, TYPES, RULES = 0x1440ACE10, 0x1440B8FE0, 0x140A617D8, 0x1440B87D0, 0x1440B47D0
USED, BASE, FLAGS, HISTORY, LOBBY = 0x1440A3CDC, 0x1440B8FD8, 0x142D7CEB8, 0x142D7EB9C, 0x142D72DE0
MODES, SESSION = 0x143ED8224, 0x143ED9A14
ALLOW, LINEAR, LINEAR_RANDOM = 0x142155DD0, 0x140E629C8, 0x140E63158
NONE = {"stats": False}
some = lambda *values: lambda mu: S["rnd"].choice(values)
NAME, PARSE = OBJECTS + 0x100, OBJECTS + 0x1000
RETURNS = {"Com_Error": lambda mu: None}
KEEP = ("Playlist_GetNumEntries",)
LISTS = (0, 1, 2, 199)


def playlists(w, rnd):
    w.write(NAME, b"mp_map\0")
    for i, playlist in enumerate(LISTS):
        at = PLAYLISTS + 0x78 * playlist
        w.write(at, struct.pack("<Q", NAME))
        w.write(at + 0x2C, struct.pack("<ii", 8 * i, rnd.choice((0, 1, 2, 3, 5, 8, 8, -1))))
        for j in range(8):
            w.write(ENTRIES + 0x28 * (8 * i + j), struct.pack("<QQQiii4x", NAME, 0, 0, rnd.randrange(9), rnd.choice((0, 1, 3, 9)), rnd.random() < 0.2))
    w.write(DEFAULT, struct.pack("<QQQiii4x", NAME, 0, 0, 3, rnd.choice((0, 2)), rnd.randrange(2)))
    w.u32(FLAGS, rnd.choice((1, 0xFFFFFFFF, 0xFFFFFFFF, 3)))
    bools(ALLOW, LINEAR, LINEAR_RANDOM)(w, rnd)
    w.u32(MODES, rnd.choice((0, 0x40, 0x41, 1)))
    w.write(HISTORY, bytes(rnd.randrange(8) for _ in range(8)) + struct.pack("<i", rnd.choice((0, 1, 2, 3, 4, 5, 6, 7, -3))))


def types(w, rnd):
    w.write(TYPES, bytes(0x20 * 64))
    for i in rnd.sample(range(64), 6):
        w.u64(TYPES + 0x20 * i + 8, NAME + 0x20 * rnd.randrange(3))
    for i, text in enumerate((b"tdm", b"DM", b"sd")):
        w.write(NAME + 0x20 * i, text + b"\0")


def rules(w, rnd):
    w.write(PARSE + 0x4400, struct.pack("<i", 2))
    w.write(PARSE, bytes(0x4400))
    for i in range(16):
        w.u32(PARSE + 0x440 * i + 0x404, 100 + i)
        w.u32(PARSE + 0x440 * i + 0x400, 200 + i)
    base = rnd.choice((0, 0, 0, 10))
    w.u32(BASE, base)
    w.u32(USED, rnd.choice((base, base + 7, 0x3FF0, 0x3FFA, 0x3FFB, 0x3FFC, 0x3FFD)))


ID = lambda rnd: rnd.choice((0, 1, 2, 199, 199, 200, -1))
LAST = lambda rnd: rnd.choice((-1, 0, 1, 2, 4, 7))
INDEX = {"Live_GetMapIndex": some(0, 0, 0, 1, 7, 39, 40, 0xFFFFFFFF)}
RAND = {"api-ms-win-crt-utility-l1-1-0.dll!rand": (returns(lambda m, mu: S["rnd"].choice((0, 1, 0x7FFF, 0x4000, S["rnd"].randrange(0x8000)))), 0)}
WEIGHT = {"Playlist_CalcTotalWeights": some(0, 1, 7, 100, 100), "Playlist_FindEntryByWeight": some(0, 1, 2, 4, 7, 8, 0xFFFFFFFF),
          "Playlist_GetPlaylistId": some(0, 1, 2, 199, 199, 200)}
CASES = [
    stat("Playlist_GetPlaylistFilename", **NONE, ret="cstr", seeds=20, more=lambda w, rnd: w.u32(SESSION, rnd.choice((0, 0x10, 0x1F, 0xEF)))),
    stat("Playlist_AppendRules", **NONE, more=rules, seeds=300, fakes={**RETURNS, "Com_GetParseThreadInfo": lambda mu: PARSE},
         inputs=lambda rnd, a: [("q", RULES + rnd.choice((0, 0, 0, 0, 10))), rnd.choice((b"rule 1\0", b"\0", b"a\0"))]),
    stat("Playlist_GetNumEntries", **NONE, more=playlists, seeds=60, inputs=lambda rnd, a: [ID(rnd)]),
    stat("Playlist_ResetWeights", **NONE, more=playlists, keep=KEEP, seeds=200, inputs=lambda rnd, a: [ID(rnd)]),
    stat("Playlist_CalcTotalWeights", **NONE, more=playlists, keep=KEEP, seeds=300, fakes=INDEX, inputs=lambda rnd, a: [ID(rnd), LAST(rnd), LAST(rnd)]),
    stat("Playlist_FindEntryByWeight", **NONE, more=playlists, keep=KEEP, seeds=400, fakes={**INDEX, **RETURNS, "Playlist_CalcTotalWeights": some(0, 4, 4)},
         inputs=lambda rnd, a: [ID(rnd), rnd.choice((0, 1, 3, 7, 12, 40)), LAST(rnd), LAST(rnd)]),
    stat("Playlist_FindGametype", **NONE, more=types, keep=("I_stricmp",), seeds=60, fakes=RETURNS, inputs=lambda rnd, a: [rnd.choice((b"TDM\0", b"dm\0", b"none\0"))]),
    stat("?Playlist_ChooseEntry@@YAHW4ControllerIndex_t@@HH@Z", **NONE, more=playlists, keep=KEEP, seeds=600, imports=RAND, fakes={**WEIGHT, **RETURNS},
         inputs=lambda rnd, a: [0, LAST(rnd), LAST(rnd)]),
    # the first argument, which nobody reads, is what is left in the register
    stat("?Playlist_ChooseEntry@@YAHXZ", **NONE, more=playlists, keep=KEEP, seeds=400, imports=RAND, fakes={**WEIGHT, **RETURNS},
         calls={"Playlist_ChooseEntry": "i:xii"}),
]
CASES += [stat("Playlist_RegisterDvars", **NONE, seeds=30, **DVARS_MADE)]
