"""live/live_stats.cpp, Store MP: the stable copy, the match history's end, probation and the tables, with
test_live_stats_store.py's parts."""
import random
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from harness import OBJECTS
from test_bg_unlockables import CHALLENGES, ITEMS, S, STRINGS, log, put, reg, seldom, state, text
from test_live_stats_store import (ATOF, BUFFER, GAME_TABLE, GAMETYPES, LOGIN, MODES, OUT, R8, R9, RCX, RDX, TIME, also, atof, bools,
                                   buffer, controller, dvars, move_to, stat, states, word)

NET, USERS, STABLE_SET, SCHEMAS = 0x144295D90, 0x143051578, 0x1442732F4, (0x1425A1BF0, 0x1425A1BA8)
SKIP, WRITE_XUID, FFOTD, DELTAS, CLIENTS = 0x1425A1D90, 0x1425A1D60, 0x1442DA6E4, 0x144273300, 0x142FFE118
VERSION, ENABLED = 0x1425A1CA8, (0x1425A1B98, 0x1425A1DB0)
LIMITS = (0x1425A1D48, 0x1425A1BC0, 0x1425A1C60, 0x1425A1E60)
SCHEMA, SERVER = OBJECTS + 0x9000, OBJECTS + 0x120000
NONE = {"stats": False}
some = lambda *values: lambda mu: S["rnd"].choice(values)
BLOCK = 0xC400


def copies(w, rnd):
    """The three kept copies of the stats, told apart by their bytes, and the users"""
    for at in (0, 0xC405, 0x1880A):
        w.write(NET + at, bytes([rnd.randrange(256)]) * BLOCK)
    w.write(NET + 0x1880A + BLOCK, bytes(5))
    for i in range(2):
        w.u64(USERS + 0x1170 * i + 0x1140, 0x900000000 + i)


BUFFERS = {"LiveStorage_GetStatsBufferWithCaller": lambda mu: S["rnd"].choice((NET, NET, NET, NET, 0)) and (
    NET + {0: 0, 1: 0, 2: 0xC405, 3: 0x1880A}[reg(mu, RDX) & 0xFFFFFFFF])}
XUIDS = some(0x900000000, 0x900000000, 0x900000001, 0, 5)


def weapons(w, rnd):
    for i in range(256):
        w.write(ITEMS + 8 + 0x98 * i, bytes(0x98))
    for i in rnd.sample(range(256), 12) + [0, 255]:
        w.write(ITEMS + 8 + 0x98 * i + 0xB, bytes([rnd.choice((4, 4, 4, 5, 0))]))
        w.u32(ITEMS + 8 + 0x98 * i + 0x14, rnd.choice((0, 0, 10, 3, 0xFFFFFFFF)))


def server(w, rnd):
    w.u64(CLIENTS, SERVER - 0x40498)


def current(mu):
    """LiveStats_GameHistory_MoveToCurrentHistory(buffer, state, index)"""
    put(reg(mu, RDX), state(S["rnd"]))
    put(reg(mu, R8), struct.pack("<I", S["rnd"].randrange(32)))
    return S["rnd"].random() < 0.9


def set_float(mu):
    log(mu.mem_read(reg(mu, RCX), 0x18) + struct.pack("<I", reg(mu, X.UC_X86_REG_XMM1) & 0xFFFFFFFF))
    return S["rnd"].randrange(2)


def cache(mu):
    log(mu.mem_read(reg(mu, RDX), 0x18))


def matches(mu):
    """LiveStats_Probation_MoveToMatchHistory(controller, mode, state, first, count)"""
    if S["rnd"].random() < 0.1:
        return 0
    put(reg(mu, R8), state(S["rnd"]))
    put(reg(mu, R9), struct.pack("<I", S["rnd"].choice((0, 1, 3, 31))))
    count = struct.unpack("<Q", bytes(mu.mem_read(reg(mu, X.UC_X86_REG_RSP) + 0x28, 8)))[0]
    put(count, struct.pack("<i", S["rnd"].choice((0, 1, 4, 5))))
    return 1


def history(mu):
    put(reg(mu, R8), state(S["rnd"]))
    return S["rnd"].randrange(2)


def points(mu):
    """LiveStats_Probation_GetProbationPoints(controller, mode, state, count, matches)"""
    put(reg(mu, R8), state(S["rnd"]))
    log(mu.mem_read(reg(mu, R9), 4))
    put(reg(mu, R9), struct.pack("<I", S["rnd"].randrange(32)))
    at = struct.unpack("<Q", bytes(mu.mem_read(reg(mu, X.UC_X86_REG_RSP) + 0x28, 8)))[0]
    put(at, struct.pack("<32I", *(S["rnd"].randrange(99) for _ in range(32))))
    S["matches"] = at
    return S["rnd"].choice((0.0, 0.5, 1.0, 3.0, 100.0, 200.0))


def forgive(mu):
    """LiveStats_Probation_ForgiveProbation(controller, mode, state, count, matches)"""
    log(mu.mem_read(reg(mu, R8), 0x18))
    log(mu.mem_read(reg(mu, R9), 4))
    at = struct.unpack("<Q", bytes(mu.mem_read(reg(mu, X.UC_X86_REG_RSP) + 0x28, 8)))[0]
    log(mu.mem_read(at, 0x80))


def set_value(mu):
    log(mu.mem_read(reg(mu, RCX), 0x18) + struct.pack("<I", reg(mu, RDX) & 0xFFFFFFFF))
    return 1


def challenge_rows(w, rnd):
    w.write(STRINGS, b"kills_with\0".ljust(0x41, b"\0"))
    for i, row in ((0, 0), (1, 1023), (5, 7), (1023, 512)):
        w.write(CHALLENGES + 0x16190 + 2 * i, struct.pack("<h", rnd.choice((row, row, row, row, -1))))
        U.challenge(w, rnd, row)
        w.write(CHALLENGES + 0x58 * row + 0x19, bytes([rnd.choice((0, 1, 2, 3, 4, 5))]))
        w.write(CHALLENGES + 0x58 * row + 8, struct.pack("<i", rnd.randrange(1 << 31)))
        w.write(CHALLENGES + 0x58 * row + 0x10, struct.pack("<H", rnd.randrange(1 << 16)))
    for i in range(31):
        w.u64(0x140D31F50 + 8 * i, STRINGS + 0x10 * (i & 3))
    U.name_tables(w, rnd)


ROWS = (0, CHALLENGES, CHALLENGES + 0x58 * 7, CHALLENGES + 0x58 * 512, CHALLENGES + 0x58 * 1023)


def next_row(mu):
    """Now and then there is no other; four at most"""
    S["tiers"] = S.get("tiers", 0) + 1
    return 0 if S["tiers"] > 4 else S["rnd"].choice(ROWS)


def deltas_csv(w, rnd):
    U.table(w, rnd)
    columns = rnd.choice((1, 3, 5, 8, 10, 10, 10, 10))
    w.write(U.TABLE, struct.pack("<QiiQQ", 0, columns, 4, U.CELLS, 0))
    cells = (b"0", b"-5", b"100", b"path/x", b"", b"37")
    for i, t in enumerate(cells):
        w.write(U.CELLTEXT + 0x20 * i, t + b"\0")
    w.write(U.CELLS, b"".join(struct.pack("<Qi4x", rnd.choice((0,) + (U.CELLTEXT + 0x20 * rnd.randrange(6),) * 9), 0) for _ in range(40)))
    w.write(FFOTD, bytes([rnd.random() < 0.9]))
    w.write(DELTAS, bytes([0x55]) * (64 * 0x48))


def to_state(mu):
    if S["rnd"].random() < 0.3:
        return 0
    put(reg(mu, RDX), state(S["rnd"]))
    return 1


def game_types_csv(w, rnd):
    rows = rnd.choice((0, 1, 5, 9))
    columns = rnd.choice((1, 2, 9, 10, 11, 11, 11, 11))
    texts = (b"0", b"1", b"", b"tdm", b"yes", b"YES", b"party", b"no", b"00")
    for i, t in enumerate(texts):
        w.write(U.CELLTEXT + 0x20 * i, t + b"\0")
    pick = {0: (0, 0, 0, 1, 2, 8), 1: (3, 3, 2), 9: (6, 6, 7), 10: (4, 5, 7)}
    cells = b""
    for i in range(rows * columns):
        kind = rnd.choice(pick.get(i % columns, (0,)))
        cells += struct.pack("<Qi4x", U.CELLTEXT + 0x20 * kind if rnd.random() < 0.95 else 0, 0)
    w.write(U.CELLS, cells + bytes(16))
    w.write(U.TABLE, struct.pack("<QiiQQ", 0, columns, rows, U.CELLS, 0))
    w.write(GAMETYPES, bytes([0x55]) * 0x184)
    w.u64(GAME_TABLE, rnd.choice((0, U.TABLE, U.TABLE)))
    S["table"] = U.TABLE


def schemas(w, rnd):
    """What DB_FindXAssetHeader finds: a root with up to four versions of a definition"""
    for i in range(4):
        w.write(SCHEMA + 0x40 * i, struct.pack("<iiQi4xQi4xQ", rnd.choice((1, 2, 2, 7, -1)), 5000, 0, 0, 0, 0,
                                               SCHEMA + 0x40 * (i + 1) if i < 3 and rnd.random() < 0.8 else 0))
    w.write(SCHEMA + 0x200, struct.pack("<QQ", 0, rnd.choice((0, SCHEMA, SCHEMA, SCHEMA))))


def set_up(mu):
    """DDL_Lookup_MoveTo and DDL_MoveTo, onto global states: what is left there is compared"""
    log(struct.pack("<Q", reg(mu, RCX)) + text(mu, reg(mu, RDX)))
    put(reg(mu, R8), state(S["rnd"]) + struct.pack("<i4x", 0))
    return 1


ASSET = {"StringTable_GetAsset": U.FACTION_FAKES["StringTable_GetAsset"]}
GET_ASSET = {"StringTable_GetAsset": "v:sx"}
CONTROLLER = lambda rnd, a: [controller(rnd)]
ZERO = lambda rnd, a: [rnd.choice((0, 0, 0, 1))]
FINISH = {"LiveStats_GameHistory_MoveToCurrentHistory": "b:qxx"}
ONLINE = lambda w, rnd: w.u32(U.SESSION, rnd.choice((4, 4, 4, 4, 12, 0)))

CASES = [
    # the copy faults for the original too when it is given no buffer
    stat("LiveStats_RestoreStatsFromStable", more=copies, fakes={**BUFFERS, "LiveStats_ReadXUIDFromStatsBuffer": XUIDS}, seeds=300, inputs=ZERO),
    stat("LiveStats_CheckXUIDAndReport", **NONE, seeds=60, more=copies, fakes={"LiveStats_ReadXUIDFromStats": XUIDS}, inputs=ZERO),
    stat("LiveStats_MakeStableStatsBuffer", more=also(copies, bools(SKIP, WRITE_XUID)), seeds=400, inputs=ZERO,
         fakes={**BUFFERS, "LiveStats_CheckXUIDAndReport": seldom}),
    stat("LiveStats_UpdateBestWeaponIndexAAR", **NONE, ddl="ms", more=weapons, seeds=100, inputs=lambda rnd, a: [buffer(rnd), buffer(rnd)],
         fakes={"LiveStats_GetLastGameWeaponStat": some(0, 1, 2, 2, 3, 7, 0xFFFFFFFF)}),
    stat("?LiveStats_GameHistory_FinishMatch@@YAXW4ClientNum_t@@HHHHHM@Z", "iiiiiif", **NONE, ddl="mrsf", more=also(server, ONLINE), seeds=600, imports=TIME,
         bits=(0, 0, 0, 5), calls={**FINISH, "SV_CacheClientStatChange": "v:ix"}, fakes={"LiveStats_GameHistory_MoveToCurrentHistory": current, "SV_CacheClientStatChange": cache},
         inputs=lambda rnd, a: [0] + a[1:]),
    stat("?LiveStats_GameHistory_FinishMatch@@YAXW4ControllerIndex_t@@H@Z", "ii", ddl="mrsf", more=ONLINE, seeds=600, imports=TIME, bits=(0, 0, 0, 5),
         calls=FINISH, fakes={"LiveStats_GameHistory_MoveToCurrentHistory": current}, inputs=lambda rnd, a: [controller(rnd), a[1]]),
    stat("LiveStats_Probation_ValidateProbationVersion", ddl="mvs", more=also(dvars(VERSION), ONLINE), seeds=700, bits=(0, 1, 2, 3),
         calls={"DDL_SetValue": "i:xxq", "LiveStats_Probation_MoveToMatchHistory": "b:isxxx", "LiveStats_GameHistory_MoveToHistory": "b:qsxi"},
         fakes={"DDL_SetValue": set_value, "LiveStats_Probation_MoveToMatchHistory": matches, "LiveStats_GameHistory_MoveToHistory": history},
         inputs=lambda rnd, a: [controller(rnd), MODES(rnd)]),
    stat("LiveStats_Probation_ShouldCheckProbation", **NONE, more=also(bools(*ENABLED), ONLINE), fakes=LOGIN, inputs=lambda rnd, a: [controller(rnd), MODES(rnd)]),
    stat("LiveStats_Probation_CheckForProbation", ddl="mvs", more=dvars(*LIMITS, floats=True), seeds=900, imports={**TIME, ATOF: (atof, 1)},
         calls={"LiveStats_Probation_GetProbationPoints": "f:iixxx", "LiveStats_Probation_ForgiveProbation": "v:iixxx"},
         fakes={**LOGIN, "LiveStats_Probation_ShouldCheckProbation": some(1, 1, 1, 0), "LiveStats_Probation_GetProbationPoints": points,
                "LiveStats_Probation_ForgiveProbation": forgive}, inputs=lambda rnd, a: [controller(rnd), MODES(rnd), rnd.randrange(2)]),
    stat("LiveStats_GetCurrentChallengeIndex", ddl="mr", more=challenge_rows, seeds=900, bits=(0, 1, 2, 99, 100, 0xFFFFFFFF), strings=(None, "kills", "stat"),
         calls={"CL_FindFirstWeaponChallengeRow": "q:iii", "CL_GetChallengeStatName": "s:qi"},
         fakes={**LOGIN, "CL_FindFirstWeaponChallengeRow": some(*ROWS), "CL_FindFirstChallengeRow": some(*ROWS), "CL_GetNextCompletedChallenge": next_row},
         inputs=lambda rnd, a: [controller(rnd), rnd.choice((0, 1, 5, 1023, 1024, 0xFFFF)), rnd.choice((-1, 0, 5, 19, 20, 29, 30))]),
    stat("LiveStats_BackupAllStats", **NONE, ddl="l", seeds=20, calls={"DDL_BitwiseCopy": "i:xxqq"}, fakes={"DDL_BitwiseCopy": U.copy},
         inputs=lambda rnd, a: [buffer(rnd), buffer(rnd)]),
    stat("LiveStats_BuildStatsDeltaTable", **NONE, more=deltas_csv, seeds=100, calls={**GET_ASSET, "LiveStats_ParsePathToState": "b:sq"},
         fakes={**ASSET, "StringTable_LookupRowNumForValue": some(-1, 0, 1, 2, 3, 4), "LiveStats_ParsePathToState": to_state}),
    stat("LiveStats_SetupStates", **NONE, more=schemas, seeds=60, calls={"DB_FindXAssetHeader": "q:isi", "DDL_Lookup_MoveTo": "i:qsq", "DDL_MoveTo": "i:qqi"},
         fakes={"DB_FindXAssetHeader": some(0, SCHEMA + 0x200, SCHEMA + 0x200, SCHEMA + 0x200), "DDL_Lookup_MoveTo": set_up}),
    stat("LiveStats_InitGameTypes", **NONE, more=game_types_csv, seeds=300, calls=GET_ASSET, fakes=ASSET, imports=U.TOLOWER),
]
