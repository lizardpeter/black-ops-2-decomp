"""live/, Store MP: the small files (Elite clans, the file share, accounts at other services, groups, the tracker),
mostly what runs when an answer of the online service is in."""
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from harness import OBJECTS
from test_bg_unlockables import S, command, log, put, reg, text
from test_live_stats_store import R8, R9, RCX, RDX, bools, also, controller, dvars, stat
from test_live_storage_store import CALLBACKS, NESTED, NUMBERS, PAYLOAD, REMOTE, TASK, TASK_ARG, TASK_OR_NONE, call_backs, clients, one_of, users

COUNTS = 0x144270D90
ELITE, FILES, ACTIVE, CLIENT_UI = 0x143024440, 0x14426F968, 0x14300D550, 0x140E61790
NONE = {"stats": False}
some = lambda *values: lambda mu: S["rnd"].choice(values)
TASKS = OBJECTS + 0x7000
VIEWS, VOTES = 0x140912DC0, 0x140912DF0


def filled(address, size):
    return lambda w, rnd: w.write(address, bytes(rnd.randrange(256) for _ in range(size)))


def answer(w, rnd):
    """A finished task, its nested one's remote task and a payload; each can be missing"""
    w.write(TASK, bytes(0x60))
    w.u32(TASK + 0x14, rnd.choice((0, 0, 1)))
    w.u64(TASK + 0x40, NESTED if rnd.random() < 0.95 else 0)
    w.u64(NESTED + 0x38, REMOTE if rnd.random() < 0.95 else 0)
    w.u64(TASK + 0x48, PAYLOAD if rnd.random() < 0.9 else 0)
    w.write(PAYLOAD, bytes(rnd.randrange(256) for _ in range(0x100)))


def elite(w, rnd):
    for i in range(2):
        at = ELITE + 0x6700 * i
        w.write(at, bytes(rnd.randrange(256) for _ in range(0x68 + 12 * 0x60)))
        for j in range(12):
            w.u64(at + 0x68 + 0x60 * j + 0x10, rnd.choice((7, 8, 9, 1 << 32 | 7)))
        w.write(at + 0x66B4, struct.pack("<ii", 5, 6))
        w.write(at + 0x66E8, struct.pack("<QIiii", 7, rnd.getrandbits(32), 3, 2, 99))


def eliteness(w, rnd):
    w.write(0x1442A2193, bytes([rnd.random() < 0.85]))
    w.write(0x1442A2193 + 0x284E8, bytes([1]))


def languages(w, rnd):
    dvars(0x142121178)(w, rnd)
    at = U.DVARS + 0x100
    if rnd.random() < 0.6:
        kind = rnd.choice((6, 7, 0))
        w.u32(at + 0x18, kind)
        w.write(at + 0x60, rnd.choice((b"11", b"13", b"12")) + b"\0")
        w.u64(at + 0x20, at + 0x60 if kind == 0 else rnd.choice((11, 13, 12)))
    for i, a in enumerate((0x142581778, 0x142581780)):
        d = U.DVARS + 0x1000 + 0x100 * i
        kind = rnd.choice((1, 1, 8))
        w.write(d + 0x18, struct.pack("<i", kind))
        w.write(d + 0x60, rnd.choice((b"0", b"1")) + b"\0")
        w.u64(d + 0x20, rnd.randrange(2) if kind == 1 else d + 0x60)
        w.u64(a, d if rnd.random() < 0.85 else 0)


SHARE = ELITE  # its 0xE3C10 bytes and more are the exe's zeroed data; nothing here reads both


def fileshare(w, rnd):
    w.u64(FILES, SHARE)
    w.u32(SHARE + 0x14, 1)
    w.u32(SHARE + 0x7EF74, rnd.choice((0, 99, 100, 101, 200)))
    w.u32(SHARE + 0x7EF78 + 0x32000, rnd.choice((0, 7, 100)))
    w.u32(SHARE + 0x7EF78 + 0x32008 + 0x32000, rnd.choice((0, 7, 100)))
    w.write(SHARE + 0xE2F88, struct.pack("<ii", rnd.choice((0, 0, 100)), rnd.choice((0, 0, 100))))
    w.u32(0x140FA54DC, 9)


def running(w, rnd):
    count = rnd.randrange(4)
    w.u64(ACTIVE, TASKS if count else 0)
    for i in range(count):
        at = TASKS + 0x60 * i
        w.write(at, struct.pack("<QQii", at + 0x60 if i + 1 < count else 0, rnd.choice((VIEWS, VOTES, 0x140912E20)), rnd.choice((0, 1, 2, 3, 4, 5, 6)), 0))
        w.write(at + 0x51, bytes([rnd.random() < 0.3]))


TABLE, ROWS = OBJECTS + 0x5000, OBJECTS + 0x5100


def table(w, rnd):
    columns, rows = rnd.choice((5, 6, 7)), rnd.choice((0, 3, 9))
    w.write(TABLE, struct.pack("<QiiQQ", 0, columns, rows, ROWS, 0))
    for i in range(columns * rows):
        w.write(ROWS + 0x10 * i, struct.pack("<Qi4x", 0 if rnd.random() < 0.15 else ROWS + 0x800 + 8 * (i % 9), 0))
    for i, s in enumerate((b"0", b"12", b"", b"199", b"200", b"-1", b"x", b"7", b"44")):
        w.write(ROWS + 0x800 + 8 * i, s + b"\0")


def get_asset(mu):
    put(reg(mu, RDX), struct.pack("<Q", S["rnd"].choice((0,) + (TABLE,) * 6)))


def tags(w, rnd):
    table(w, rnd)
    w.u32(0x142132800, rnd.choice((0, 5, 31, 0xFFFFFFFF)))
    for i in range(6):
        w.write(TASKS + 0x18 * i, struct.pack("<QQQ", 0, rnd.choice((1, 1, 2, 2, 3, 4, 1 << 32 | 1)), rnd.choice((0, 2, 4, 8, 9, 30, 1 << 40))))


def groups(w, rnd):
    w.write(0x144270D81, b"\0")
    w.write(TABLE, struct.pack("<QQQii", 0, 0, 0, rnd.choice((0, 1, 5, -1)), rnd.randrange(900)))


def group_id(mu):
    """LiveGroups_GetGroupID(path, offset, set)"""
    if S["rnd"].random() < 0.2:
        return 0
    put(reg(mu, RDX), struct.pack("<i", S["rnd"].choice((-1, -1, 0, 3, 40))))
    put(reg(mu, R8), struct.pack("<Q", TABLE))
    return 1


def tracker(w, rnd):
    table(w, rnd)
    w.u64(0x1421615E8, rnd.choice((0, TABLE, TABLE)))


def twitter(w, rnd):
    answer(w, rnd)
    w.write(PAYLOAD + 0x90, struct.pack("<iiQQiiQQ", rnd.choice((0, 3, 9, 50)), 0, OBJECTS + 0x800, OBJECTS + 0x810, 0, 0, one_of(rnd), one_of(rnd)))


def in_game(w, rnd):
    clients(w, rnd)
    w.u32(CLIENT_UI, rnd.getrandbits(32))


def lobby(w, rnd):
    bools(0x141F048F0)(w, rnd)
    w.u32(0x142D7CE6C, rnd.choice((0, 1, 256)))
    w.write(0x142D7CE41, bytes([rnd.randrange(2)]))


def items(w, rnd):
    dvars(0x141F04A08)(w, rnd)
    for a in (0x141F04A00, 0x141F04A04, 0x141F04A10, 0x141F04A14):
        w.u32(a, rnd.getrandbits(32) & rnd.getrandbits(32))


LOGIN = {"calls": {"bdLobbyService_getStatus": "i:q"}, "fakes": {"bdLobbyService_getStatus": some(2, 2, 2, 1)}}
CTOR = ("?0bdTeamMember", "?1bdTeamMember")
ASSET = {"StringTable_GetAsset": "v:sx"}
CASES = [
    stat("LiveElite_GetStatValue", ddl="mr", more=eliteness, inputs=lambda rnd, a: [rnd.choice((0, 0, 1)), rnd.choice((0, 1, 2, 2, 3, -1))]),
    stat("LiveElite_GetMembersSuccess", **NONE, more=also(answer, elite), seeds=200, keep=CTOR, fakes=NUMBERS, inputs=TASK_OR_NONE),
    stat("LiveElite_GetClanXPAndLevelSuccess", **NONE, more=also(answer, elite), seeds=60, keep=CTOR, inputs=TASK_OR_NONE),
    stat("LiveElite_GetMembershipSuccess", **NONE, more=also(answer, elite), seeds=60, fakes=NUMBERS, inputs=TASK_OR_NONE),
    stat("LiveElite_GetTeamPublicProfileSuccess", **NONE, more=also(answer, elite), seeds=60, fakes=NUMBERS, inputs=TASK_OR_NONE),
    stat("LiveElite_IsAvailable", **NONE, more=languages, seeds=300, fakes={"Com_IsDedicatedServer": some(0, 0, 0, 1)}),
    stat("LiveFileShare_IsReady", **NONE, more=running, seeds=300, inputs=lambda rnd, a: [controller(rnd), rnd.randrange(2)]),
    stat("LiveFileShare_GetIndexFromGameType", **NONE, more=table, seeds=200, inputs=lambda rnd, a: [b"tdm\0", b"x\0"], calls=ASSET,
         fakes={"StringTable_GetAsset": get_asset, "?StringTable_LookupRowNumForValue@@YAHPEBUStringTable@@HPEBDH1H1@Z": some(0, 1, 2, 3, 0xFFFFFFFF)}),
    stat("LiveFileshare_TagSanityCheck", **NONE, more=tags, seeds=600, fakes={"StringTable_GetAsset": get_asset}, calls=ASSET,
         inputs=lambda rnd, a: [("q", TASKS), rnd.choice((0, 1, 2, 3, 4, 5, 6, -1, 61, 60))]),
    stat("LiveFileshare_GetVoteStatsSuccess", **NONE, more=also(answer, fileshare), seeds=100, fakes=NUMBERS, inputs=TASK_OR_NONE),
    stat("LiveFileshare_GetViewStatsSuccess", **NONE, more=also(answer, fileshare), seeds=100, fakes={**NUMBERS, "LiveFileshare_GetStats": lambda mu: log(mu.mem_read(reg(mu, R9), 16))}, inputs=TASK_OR_NONE,
         calls={"LiveFileshare_GetStats": "v:iiixxqi"}),
    stat("LiveYouTube_UnregisterAccountSuccess", **NONE, more=also(answer, filled(0x142FF49F0, 0x1908), filled(0x142FF62C8, 0x20)), seeds=20, inputs=TASK_ARG),
    stat("LiveTwitch_UnregisterAccountSuccess", **NONE, more=also(answer, filled(0x142FF2BC0, 0xA60)), seeds=20, inputs=TASK_OR_NONE),
    stat("LiveTwitter_UnregisterAccountSuccess", **NONE, more=also(answer, filled(0x14304F7B0, 0x150)), seeds=20, inputs=TASK_OR_NONE),
    stat("LiveTwitter_SearchSuccess", **NONE, more=twitter, seeds=200, inputs=TASK_OR_NONE, observe=call_backs("v:i")["observe"],
         fakes={**NUMBERS, **call_backs("v:i")["fakes"]}),
    stat("LiveTracker_WriteByName", **NONE, more=tracker, seeds=300, inputs=lambda rnd, a: [b"kills\0", ("q", 7 << 33), 3],
         fakes={"StringTable_GetAsset": get_asset, "?StringTable_LookupRowNumForValue@@YAHPEBUStringTable@@HPEBD@Z": some(0, 1, 2, 3, 0xFFFFFFFF)}),
    stat("LiveTracker_WriteForAllLocalUsers", **NONE, more=users, seeds=60, **LOGIN),
    stat("Live_DoubleXPUpdateMapPackInfoCmd", **NONE, more=also(users, lambda w, rnd: w.write(0x143ED0A64, bytes([rnd.randrange(2)]))), seeds=60,
         calls=LOGIN["calls"], fakes={**LOGIN["fakes"], "Live_IsAnyUserInGame": some(0, 0, 0, 1)}),
    stat("Live_CloseAllBusyPopups_f", **NONE, more=also(clients, filled(0x144261B6E, 1)), seeds=60),
    stat("Live_IsAnyUserInGame", **NONE, more=in_game, seeds=100),
    stat("IsServerRunning", **NONE, more=lobby, seeds=100, calls={"Com_IsRunningMenuLevel": "b:x"}),
    stat("LiveStorage_SetFFOTDVersion_f", **NONE, seeds=60, more=command((U.NUMBERS,))),
    stat("HasMTX", **NONE, ret="bool", more=items, seeds=400, inputs=lambda rnd, a: [rnd.choice((-1, rnd.randrange(64), rnd.randrange(64)))]),
    stat("LiveGroups_GetCount", **NONE, more=also(groups, filled(COUNTS, 0x1000)), seeds=200, calls={"LiveGroups_GetGroupID": "b:sxx"}, fakes={"LiveGroups_GetGroupID": group_id}, inputs=lambda rnd, a: [b"online\0"]),
]


FOUND, CREATED = OBJECTS + 0xD000, OBJECTS + 0xD100
FIND_DVAR = "?Dvar_FindMalleableVar@@YAPEAUdvar_t@@PEBD@Z"


def variant(value, domain):
    """Dvar_RegisterNew's or Dvar_Reregister's value and domain, as their type has them; the rest is the stack's"""
    def run(mu):
        kind = reg(mu, RDX) & 0xFFFFFFFF if value else stack_arg(mu, 0, reg(mu, R8)) & 0xFFFFFFFF
        at = (reg(mu, R9), stack_arg(mu, 4)) if value else (stack_arg(mu, 4), stack_arg(mu, 5))
        size, limits = {1: (1, 16), 6: (4, 8)}.get(kind, (8, 16))
        data = bytes(mu.mem_read(at[0], size))
        if size == 8:  # a string's address
            data = text(mu, struct.unpack("<Q", data)[0])
        log(struct.pack("<I", kind) + data + bytes(mu.mem_read(at[1], limits)))
        return CREATED + 0x10 * S["rnd"].randrange(8) if value else 0
    return run


def stack_arg(mu, i, register=None):
    """The i-th argument from the stack"""
    return register if register is not None else struct.unpack("<Q", bytes(mu.mem_read(reg(mu, X.UC_X86_REG_RSP) + 8 + 8 * i, 8)))[0]


DVARS_MADE = {"keep": ("_Dvar_RegisterBool", "_Dvar_RegisterInt", "_Dvar_RegisterString"),
              "calls": {"Dvar_FindMalleableVar": "q:s", "Dvar_RegisterNew": "q:siixxs", "Dvar_Reregister": "v:qsiixxs"},
              "fakes": {FIND_DVAR: lambda mu: S["rnd"].choice((0, FOUND)), "Dvar_RegisterNew": variant(1, 1), "Dvar_Reregister": variant(0, 0)}}
CASES += [stat("LiveElite_Init", **NONE, seeds=30, **DVARS_MADE)]


def sixty_four(m, mu):
    """_atoi64"""
    digits = text(mu, reg(mu, RCX))
    mu.reg_write(X.UC_X86_REG_RAX, int(digits) & 0xFFFFFFFFFFFFFFFF if digits.lstrip(b"-").isdigit() else 0)


def page(mu):
    """LiveStorage_FileShare_LoadPage(controller, count, files, ..): the file's ID is on the caller's stack"""
    log(mu.mem_read(reg(mu, R8) + 8, 8))


CASES += [stat("LiveFileshare_CopyFileCmd", **NONE, more=also(command(((b"77", b"1234567890123", b"x", b""), (b"0", b"1", b"2"), U.NUMBERS)), filled(0x14302AB40, 0xA40)), seeds=200,
               imports={"api-ms-win-crt-convert-l1-1-0.dll!_atoi64": (sixty_four, 0)}, fakes={"LiveStorage_FileShare_LoadPage": page},
               calls={"bdFileID_construct": "v:x", "bdFileID_destroy": "v:x", "LiveStorage_FileShare_LoadPage": "v:iixiqqiqq"})]
