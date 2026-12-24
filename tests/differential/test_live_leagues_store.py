"""live/live_leagues.cpp, Store MP: league files' tokens, and the league statistics' tasks. sscanf and _snprintf are
replaced: what they are given is compared, and what they answer is made up."""
import random
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from harness import OBJECTS
from test_bg_unlockables import S, STRINGS, log, put, reg, text
from test_live_stats_store import R8, R9, RCX, RDX, controller, returns, stat
from test_live_storage_store import ACTIVE, CALLBACKS, CLOCK, NESTED, NUMBERS, PAYLOAD, REMOTE, TASK, TASK_ARG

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



REF, SERVICE, OLDTASK, MEMBERS = OBJECTS + 0xA000, OBJECTS + 0xB000, OBJECTS + 0xC000, OBJECTS + 0x700
LOOKUP, SEASONS, RELEASE = 0x142FED550, 0x6C218, CALLBACKS[0]


def request(result):
    """A service's request (this, returned reference, ..): the reference is to a remote task, or to none"""
    def run(mu):
        task = S["rnd"].choice(result)
        put(reg(mu, RDX), struct.pack("<Q", task))
        return reg(mu, RDX)
    return run


def services(w, rnd):
    """Remote tasks counted once or twice, whose table's first function (CALLBACKS[0]) frees them, and a new task's record"""
    w.u64(SERVICE + 0x100, RELEASE)
    for at in (REF, REF + 0x100, REMOTE):
        w.write(at, bytes(0x60))
        w.write(at, struct.pack("<QI", SERVICE + 0x100, rnd.choice((1, 2, 2))))
    w.write(OLDTASK, bytes(0x60))
    w.u64(OLDTASK + 0x38, rnd.choice((0, 0, REF + 0x100)))
    w.u64(ACTIVE, rnd.choice((0, OLDTASK + 0x100)))
    w.write(OLDTASK + 0x100, struct.pack("<QQii", 0, rnd.choice((0x1408F7220, 0x1408F7250)), rnd.choice((2, 2, 3, 6)), 0) + bytes(0x48))


def teams(w, rnd):
    services(w, rnd)
    w.write(MEMBERS, struct.pack("<6Q", 5, 6, 7, 8, 9, 10))
    for i in range(12):
        members = [5, 6, 7, 8, 9, 10] if rnd.random() < 0.15 else [5, 6, 0, 1, 2, 3]
        w.write(LOOKUP + 0x48 * i, struct.pack("<ii6QQQ", rnd.choice((0, 2, 3, 3)), rnd.randrange(1000), *members, 0, rnd.choice((0, 77))))
    for i in range(2):
        w.u32(LOOKUPS + STRIDE * i + 4, 3)
        w.u64(LOOKUPS + STRIDE * i + TEAMS + 0x6B0C8, rnd.choice((0, 5, 6)))
        w.u64(0x143051578 + 0x1170 * i + 0x1140, 6)


def seasons(w, rnd):
    services(w, rnd)
    w.u32(COUNT, rnd.choice((0, 1, 3, 8)))
    for i in range(2):
        at = LOOKUPS + STRIDE * i
        for season in range(8):
            w.write(at + SEASONS + 0x188 * season, bytes(rnd.randrange(256) for _ in range(0x180)) + struct.pack("<i", rnd.choice((0, 1, 5, 16))))
        w.write(at + 0xEE660, struct.pack("<Qhhi", 99, rnd.choice((0, 0, 2, 7)), 0, 0))
    w.write(TASK, bytes(0x60))
    w.u32(TASK + 0x14, rnd.choice((0, 0, 1)))
    w.u64(TASK + 0x38, REMOTE)
    w.u64(TASK + 0x48, LOOKUPS + SEASONS)


def ids(mu):
    """getSubdivisionInfos(this, reference, IDs, results, count)"""
    count = stack(mu, 4) & 0xFFFFFFFF
    log(struct.pack("<I", count) + bytes(mu.mem_read(reg(mu, R8), 8 * count)))
    return request((0, REF, REF, REF))(mu)


def make_time(m, mu):
    """_mktime64: a zone two hours from Greenwich"""
    t = struct.unpack("<9i", bytes(mu.mem_read(reg(mu, RCX), 36)))
    log(struct.pack("<9i", *t))
    return ((t[5] * 372 + t[4] * 31 + t[3]) * 86400 + t[2] * 3600 + t[1] * 60 + t[0] - 7200) & 0xFFFFFFFFFFFFFFFF


def date(mu):
    """sscanf(text, .., year, month, day, hour, minute)"""
    log(text(mu, reg(mu, RCX)) + text(mu, reg(mu, RDX)))
    for at, v in zip((reg(mu, R8), reg(mu, R9), stack(mu, 4), stack(mu, 5), stack(mu, 6)), (2012, 11, 13, 8, 30)):
        put(at, struct.pack("<i", v))
    return S["rnd"].choice((5, 5, 4))


def memcmp(m, mu):
    a, b = (bytes(mu.mem_read(reg(mu, r), reg(mu, R8))) for r in (RCX, RDX))
    return (a > b) - (a < b)


MEMORY = {**CLOCK, "vcruntime140.dll!memcmp": (returns(memcmp), 0)}
ASKED = {"fakes": {"dwGetTwitchService": lambda mu: S["rnd"].choice((0,) + (SERVICE,) * 8), "bdLobbyService_getLeague": lambda mu: S["rnd"].choice((0,) + (SERVICE,) * 8),
                   "getTeamID@bdLeague": request((0, REF, REF, REF)), "getSubdivisionInfos@bdLeague": ids, "TaskManager2_CreateTask": lambda mu: OLDTASK, RELEASE: lambda mu: None},
         "observe": {RELEASE: "qi"}}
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
    stat("GetTokenTime", **NONE, seeds=20, calls={"sscanf": "i:xs"}, imports={"api-ms-win-crt-time-l1-1-0.dll!_mktime64": (returns(make_time), 1)},
         fakes={"sscanf": date, "GetTokenString": lambda mu: STRINGS}, inputs=lambda rnd, a: [("q", TOKENS)]),
    stat("League_GetTeamID", **NONE, more=teams, seeds=600, imports=MEMORY, calls={"getTeamID@bdLeague": "q:qxqiq"}, **ASKED,
         inputs=lambda rnd, a: [rnd.randrange(2), ("q", MEMBERS), rnd.choice((2, 3, 3)), OUT[0]]),
    stat("League_FetchTeamsList", **NONE, more=teams, seeds=300, calls={"getTeamID@bdLeague": "q:qxqiq"}, **ASKED,
         inputs=lambda rnd, a: [rnd.randrange(2), rnd.choice((0, 0, 12)), rnd.choice((5, 12, 13)), ("q", rnd.choice((0, 5, 6)))]),
    stat("League_FetchLeagueHistorySuccess", **NONE, more=seasons, seeds=200, calls={"getSubdivisionInfos@bdLeague": "q:qxxqi"}, observe=ASKED["observe"],
         fakes={**ASKED["fakes"], **NUMBERS, "League_FetchLeagueHistoryInternal": some(0, 0, 1)}, inputs=TASK_ARG),
]
