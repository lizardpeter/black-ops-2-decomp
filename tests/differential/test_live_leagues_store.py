"""live/live_leagues.cpp, Store MP: league files' tokens, and the league statistics' tasks. sscanf and _snprintf are
replaced: what they are given is compared, and what they answer is made up."""
import random
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from harness import OBJECTS
from test_bg_unlockables import S, STRINGS, log, put, reg, text
from test_live_stats_store import R8, R9, RCX, RDX, controller, stat
from test_live_storage_store import CLOCK, NESTED, NUMBERS, PAYLOAD, REMOTE, TASK, TASK_ARG

LOOKUPS, STRIDE, TEAMS, INFOS, COUNT, END, PARSE = 0x142EFEE20, 0xEE730, 0x1140, 0x1140 + 0x3498, 0x143ED7810, 0x143ED7818, 0x143ED78A0
TOKENS, NEXT = OBJECTS + 0x1000, OBJECTS + 0x9000
NONE = {"stats": False}
some = lambda *values: lambda mu: S["rnd"].choice(values)
stack = lambda mu, i: struct.unpack("<Q", bytes(mu.mem_read(reg(mu, X.UC_X86_REG_RSP) + 8 + 8 * i, 8)))[0]


def sscanf(mu):
    """(text, "%d,%d,%d,%d", version, division, solo, name)"""
    log(text(mu, reg(mu, RDX)))
    count = S["rnd"].choice((2, 2, 3, 3, 4, 4, 1, 0, 0xFFFFFFFF))
    version = S["rnd"].choice((count - 1, count - 1, count - 1, 1, 2, 3, 0)) & 0xFFFFFFFF
    values = (version, S["rnd"].choice((0, 0, 1, 7)), S["rnd"].choice((0, 1, 1, 2)), S["rnd"].randrange(99))
    for at, v in list(zip((reg(mu, R8), reg(mu, R9), stack(mu, 4), stack(mu, 5)), values))[:count if count < 5 else 0]:
        put(at, struct.pack("<I", v))
    return count


def snprintf(mu):
    """(buffer, size, format, ..): 20 characters at the first call, 3 at the others"""
    fmt = text(mu, reg(mu, R8))
    log(struct.pack("<Q", reg(mu, RDX)) + fmt)
    if fmt.startswith(b"%"):
        log(struct.pack("<I", reg(mu, R9) & 0xFFFFFFFF) + b"".join(
            text(mu, stack(mu, i)) if i == 8 else struct.pack("<Q", stack(mu, i)) for i in range(4, 10)))
    else:
        log(struct.pack("<Q", reg(mu, R9) if fmt == b",%f" else reg(mu, R9) & 0xFFFFFFFF))
    out = b"x" * (20 if fmt.startswith(b"%") else 3)
    S["w"].m.program_write(reg(mu, RCX), out + b"\0")
    return len(out)


SCAN = {"calls": {"sscanf": "i:sx"}, "fakes": {"sscanf": sscanf}}


def tokens(w, rnd):
    """A tree of tokens, one after another, and the text they are of"""
    for i in range(24):
        a = rnd.randrange(300)
        w.write(TOKENS + 0x20 * i, struct.pack("<iiiiQi4x", rnd.choice((0, 1, 2, 3, 4, 5, -1)), a, a + rnd.choice((0, 3, 126, 127, 128, 400)),
                                               rnd.choice((0, 0, 1, 2, -1)), 0, 0))
    w.u64(END, TOKENS + 0x20 * rnd.choice((0, 3, 10, 24)))
    w.write(NEXT, bytes(rnd.randrange(1, 256) for _ in range(800)) + b"\0")
    w.u64(PARSE, NEXT)


def lookups(w, rnd):
    for i in range(2):
        at = LOOKUPS + STRIDE * i
        w.write(at, bytes(rnd.randrange(256) for _ in range(0x90)))
        w.write(at, struct.pack("<iiii", rnd.randrange(11), rnd.randrange(50), 0, rnd.choice((0, 1, 9, 10, 11))))
        w.write(at + 0x90, struct.pack("<Q", rnd.getrandbits(64)))
        w.write(at + 0x1098, struct.pack("<I", rnd.choice((0, 5, 5, 5))))
        w.write(at + 0x10A8, bytes(rnd.randrange(128) for _ in range(0x60)))
        w.write(at + 0x10E8, struct.pack("<3f", *(rnd.choice((0.0, 1.5, -2.25)) for _ in "abc")))
        w.write(at + 0xEE720, struct.pack("<Qi", rnd.choice((0, 5)), 77))
        w.write(at + 0x75, bytes([rnd.random() < 0.15]))
        w.write(at + TEAMS, struct.pack("<I5i", 0, 0, 3, rnd.choice((4, 5)), 0, rnd.randrange(99)))
        w.write(at + INFOS, bytes(0x100))
        for team in range(12):
            info = at + INFOS + 0x8150 * team
            w.u64(info, rnd.choice((7, 7, 8, 1 << 40 | 7)))
            for j in range(8):
                w.write(info + 8 + 0x1028 * j + 0x10, struct.pack("<QQ", rnd.choice((4, 5, 1 << 33 | 4)), rnd.getrandbits(64)))
                w.u32(info + 8 + 0x1028 * j + 0x1020, rnd.choice((0, 9, 9, 9)))
    w.u32(COUNT, rnd.choice((0, 1, 3, 8)))
    w.write(PAYLOAD, struct.pack("<Q", 7) + bytes(rnd.randrange(256) for _ in range(0x40)))
    w.write(TASK, bytes(0x60))
    w.u32(TASK + 0x14, rnd.choice((0, 0, 1)))
    w.u64(TASK + 0x38, rnd.choice((0, REMOTE, REMOTE, REMOTE, REMOTE)))
    w.u64(TASK + 0x48, PAYLOAD)


def found(mu):
    """League_FindTeamAndLeagueInFetchedData(controller, team, league, subdivision, in placement)"""
    if S["rnd"].random() < 0.3:
        return 0
    put(reg(mu, R9), struct.pack("<Q", S["rnd"].getrandbits(64)))
    put(stack(mu, 4), bytes([S["rnd"].randrange(2)]))
    return 1


OUT = [("q", OBJECTS + 0x800 + 0x10 * i) for i in range(4)]
CASES = [
    stat("GetEndToken", **NONE, more=tokens, keep=("GetEndToken",), inputs=lambda rnd, a: [("q", TOKENS + 0x20 * rnd.randrange(12))]),
    stat("GetTokenString", **NONE, more=tokens, ret="cstr", inputs=lambda rnd, a: [("q", TOKENS + 0x20 * rnd.randrange(24))]),
    stat("League_MSGReadStats", **NONE, seeds=60, fakes={"MSG_ReadLong": some(0, 1, 0xFFFFFFFF, 0x3F800000, 77)}, inputs=lambda rnd, a: [OUT[0], ("q", OBJECTS + 0x900)]),
    stat("LeagueFetchSoloTeamIDSuccess", **NONE, seeds=20, more=lookups, inputs=TASK_ARG),
    stat("ParseMetaData", **NONE, **SCAN, inputs=lambda rnd, a: [("q", STRINGS), rnd.choice((0, 5, 5, 5)), OUT[0], OUT[1], OUT[2]]),
    stat("League_FetchSubdivisionSuccess", **NONE, more=lookups, seeds=200, calls={"ParseMetaData": "b:qiqqq"},
         fakes={**NUMBERS, "ParseMetaData": some(0, 1, 1)}, inputs=TASK_ARG),
    stat("League_RefetchSubdivisionSuccess", **NONE, more=lookups, seeds=200, calls={"ParseMetaData": "b:qiqqq"}, fakes={"ParseMetaData": some(0, 1, 1)}, inputs=TASK_ARG),
    stat("League_UploadStatsSuccess", **NONE, more=lookups, seeds=20, inputs=TASK_ARG),
    stat("League_UploadStatsFailure", **NONE, more=lookups, seeds=200, calls={"Sys_Error": "v:sq"}, inputs=TASK_ARG,
         fakes={"bdRemoteTask_getErrorCode": some(0x2008, 0x200C, 0x200C, 0, 1), "Sys_Error": lambda mu: None}),
    stat("League_FetchLbDataSuccess", **NONE, more=lookups, seeds=40, imports=CLOCK, fakes=NUMBERS, inputs=TASK_ARG),
    stat("League_FindTeamAndLeagueInFetchedData", **NONE, **SCAN, more=lookups, seeds=300,
         inputs=lambda rnd, a: [rnd.randrange(2), ("q", rnd.choice((7, 7, 8, 9))), rnd.choice((4, 5)), OUT[0], OUT[1]]),
    stat("League_FetchAllInfoForTeamInLeagueSuccess", **NONE, more=lookups, seeds=100, imports=CLOCK,
         calls={"League_FindTeamAndLeagueInFetchedData": "b:iqixx"}, fakes={"League_FindTeamAndLeagueInFetchedData": found}, inputs=TASK_ARG),
    stat("League_RecordEvent", **NONE, more=lookups, seeds=60, calls={"snprintf": "i:xx", "dwRecordEvent": "v:iiixi"},
         fakes={"snprintf": snprintf, "dwRecordEvent": lambda mu: log(text(mu, reg(mu, R9)))}, inputs=lambda rnd, a: [rnd.randrange(2), b"event\0"]),
]
