"""live/live_stats.cpp, Store MP: the functions around the player's stats buffer, with test_bg_unlockables.py's parts
(its docstring says how DDL_MoveTo and the values read are made up and compared).

- DDL_Lookup_MoveTo and DDL_ReadValueInternal, replaced, leave a made-up position and value the same way; the names and
  positions they are given are written to LOG.
- What a DDL_ReadValueInternal that wasn't called would have left in a caller's local isn't compared (LiveStats_
  GameHistory_IncCompletionStat writes it regardless): `value_read`.
"""
import functools
import random
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
from auto import POOL
from harness import OBJECTS
from test_bg_unlockables import CHALLENGES, ITEMS, S, STRINGS, case, command, dvar, log, put, reg, seldom, state, text

R9 = X.UC_X86_REG_R9
RCX, RDX, R8 = X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8
STATE, BUFFER = OBJECTS + 0x100, OBJECTS + 0x4000
OLD_XP, DELTAS, SCHEMA, GAMETYPES, GAME_TABLE = 0x14427315C, 0x144273300, 0x1425A1BF0, 0x144273170, 0x142161608
CAC, RANKXP, UTC_OFFSET, USERS = 0x1425A1C78, 0x1425A1CE0, 0x144275934, 0x143051578


def move_to(mu):
    """DDL_MoveTo: from a global state by its address, from a caller's local by its contents"""
    start = reg(mu, RCX)
    log(struct.pack("<Q", start) if start > 0x140000000 or start >= OBJECTS else mu.mem_read(start, 0x18))
    return U.move_to(mu)


def lookup_to(mu):
    """DDL_Lookup_MoveTo(from, name, to)"""
    log(struct.pack("<Q", reg(mu, RCX)) if reg(mu, RCX) > 0x140000000 else mu.mem_read(reg(mu, RCX), 0x18))
    log(text(mu, reg(mu, RDX)))
    if S["rnd"].random() < 0.1:
        return 0
    put(reg(mu, R8), state(S["rnd"]))
    return S["rnd"].choice((1, 1, 2, -1))


def read_value(mu):
    """DDL_ReadValueInternal(state, offset, result, buffer)"""
    log(mu.mem_read(reg(mu, RCX), 0x18))
    if S["rnd"].random() < 0.1:
        return 0
    S["value_read"] = True
    put(reg(mu, R8), struct.pack("<Q", S["rnd"].choice(S["bits"]) | S["rnd"].randrange(3) << 32))
    return 1


def read_state(result):
    """A reader or writer with the state first and (offset, .., buffer) after"""
    def fake(mu):
        log(mu.mem_read(reg(mu, RCX), 0x18))
        return S["rnd"].choice(result)
    return fake


def set_float(mu):
    log(mu.mem_read(reg(mu, RCX), 0x18) + struct.pack("<I", reg(mu, X.UC_X86_REG_XMM1) & 0xFFFFFFFF))
    return S["rnd"].randrange(2)


def set_read(mu):
    """DDL_SetInt with a value that may never have been read"""
    log(mu.mem_read(reg(mu, RCX), 0x18))
    if S.get("value_read"):
        log(struct.pack("<I", reg(mu, RDX) & 0xFFFFFFFF))
    return S["rnd"].randrange(2)


def returns(fn):
    """An import's model that leaves fn's result in RAX"""
    return lambda m, mu: mu.reg_write(X.UC_X86_REG_RAX, fn(m, mu) & 0xFFFFFFFFFFFFFFFF)


def utc(m, mu):
    mu.reg_write(X.UC_X86_REG_RAX, 0x65000000 + S["rnd"].randrange(1000))


TIME = {"api-ms-win-crt-time-l1-1-0.dll!_time64": (utc, 1)}
ATOF = "api-ms-win-crt-convert-l1-1-0.dll!atof"


def atof(m, mu):
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", float(text(mu, reg(mu, RCX)) or 0)))[0])


TEXT = (None, "kills", "", "RANKXP", "wins")
PARTS = {
    "m": ("DDL_MoveTo", "i:xxi", move_to),
    # what each callee takes, and what replaces it; the states and values that are locals are logged instead
    "l": ("DDL_Lookup_MoveTo", "i:xxx", lookup_to),
    "v": ("DDL_ReadValueInternal", "i:xixq", read_value),
    "s": ("DDL_SetInt", "i:xiq", U.set_int),
    "S": ("DDL_SetInt", "i:xxq", set_read),
    "i": ("DDL_WriteIntValueInternal", "i:xiiq", read_state((0, 1))),
    "q": ("DDL_WriteInt64ValueInternal", "i:xiqq", read_state((0, 1))),
    "t": ("DDL_WriteStringValueInternal", "i:xisq", read_state((0, 1))),
    "Q": ("DDL_ReadInt64ValueInternal", "q:xiq", read_state((0, 5, 1 << 40, POOL))),
    "V": ("DDL_SetValue", "i:xsq", read_state((0, 1))),
    "w": ("DDL_WriteUIntValueIfChanged", "i:qiii", U.write_if_changed),
    "f": ("DDL_SetFloat", "i:xxq", set_float),
}


def stat(name, args=None, ddl="", stats=True, calls=None, fakes=None, **kw):
    """case() with more of the DDL functions replaced (the letters of PARTS, with case()'s m and r)."""
    kw.setdefault("strings", TEXT)
    kw.setdefault("seeds", 400)
    parts = [PARTS[c] for c in ddl if c in PARTS]
    return case(name, args, ddl=ddl, stats=stats, calls={**{n: c for n, c, _ in parts}, **(calls or {})},
                fakes={**U.VA, **{n: f for n, _, f in parts}, **(fakes or {})}, **kw)


def states(*addresses):
    """The global states a function starts from, or reads at."""
    def more(w, rnd):
        for a in addresses:
            w.write(a, state(rnd) + struct.pack("<i4x", 77))
        w.write(STATE, state(rnd) + struct.pack("<i4x", 77))
    return more


def dvars(*addresses, floats=False):
    """Dvars of each type they are read by."""
    def more(w, rnd):
        for i, a in enumerate(addresses):
            at = U.DVARS + 0x100 * (i + 1)
            kind = rnd.choice((0, 2, 2, 6, 6, 8) if floats else (0, 1, 2, 6, 6, 7, 8))
            w.write(at, struct.pack("<QQQi4x", 0, 0, 0, kind))
            w.write(at + 0x20, struct.pack("<Q", at + 0x60) if kind in (0, 8) else
                    struct.pack("<fI", rnd.choice((0.0, 1.0, 2.9, -3.5, 100.0)), 0) if kind == 2 else
                    struct.pack("<iI", rnd.choice((0, 1, 2, 3, 40, -1)) if kind > 1 else rnd.randrange(2), 0))
            w.write(at + 0x60, rnd.choice((b"0", b"1", b"7", b"-2")) + b"\0")
            w.u64(a, at if rnd.random() < 0.9 else 0)
    return more


def bools(*addresses):
    """Dvars read as bools"""
    return lambda w, rnd: [dvar(w, rnd, a, U.DVARS + 0x100 * (i + 1)) for i, a in enumerate(addresses)]


def also(*setups):
    return lambda w, rnd: [f(w, rnd) for f in setups]


controller = lambda rnd: rnd.choice((0, 0, 0, 1, 2, -1))
location = lambda rnd: rnd.randrange(-1, 6)
word = lambda rnd: rnd.choice((b"kills\0", b"\0", b"RANKXP\0", 0))
buffer = lambda rnd: ("q", rnd.choice((0, BUFFER, BUFFER, BUFFER, BUFFER + 8)))
MODES = lambda rnd: rnd.choice((0, 6, 6, 1))
WORDS = (b"kills", b"RANKXP", b"", None)


def deltas(w, rnd):
    """The anti-cheat's rows, a few of them in use"""
    rows = bytearray(64 * 0x48)
    for i in rnd.sample(range(64), 6) + [0, 63]:
        rows[0x48 * i:0x48 * i + 0x48] = state(rnd) + struct.pack("<i4x10i", 9, *(rnd.randrange(-50, 50) for _ in range(7)),
                                                                 rnd.randrange(2) | rnd.randrange(2) << 8, 0, 0)
    w.write(DELTAS, bytes(rows))


def schema(w, rnd):
    w.u64(SCHEMA, rnd.choice((0, U.DDL, U.DDL, U.DDL, U.DDL, U.DDL)))


def cmd_path(mu):
    """DDL_GetStateForCmdPath(state, first, end)"""
    log(mu.mem_read(reg(mu, RCX), 0x18))
    if S["rnd"].random() < 0.15:
        return 0
    put(reg(mu, RCX), state(S["rnd"]))
    return 1


def localized(mu):
    return S["rnd"].choice((0, STRINGS, STRINGS + 0x10))


def history(mu):
    """LiveStats_GameHistory_MoveToHistory(buffer, mode, state, index)"""
    put(reg(mu, R8), state(S["rnd"]))
    return S["rnd"].randrange(2)


def probation(w, rnd):
    count = rnd.choice((0, 1, 2, 5, 31))
    w.write(OBJECTS + 0x200, struct.pack("<i", count))
    w.write(OBJECTS + 0x210, struct.pack("<32I", *(rnd.randrange(32) for _ in range(32))))


def challenge_items(w, rnd):
    """Weapons of a few groups, and a challenge that leaves some out"""
    for i in range(256):
        w.write(ITEMS + 8 + 0x98 * i, bytes(0x98))
    for i in rnd.sample(range(256), 20) + [0, 255]:
        w.write(ITEMS + 8 + 0x98 * i + 0xB, bytes([rnd.choice((4, 4, 4, 5, 0, 0xFC))]))
        w.u32(ITEMS + 8 + 0x98 * i + 0x18, rnd.choice((2, 2, 3, 0xFFFFFFFF)))
    row = bytearray(0x58)
    row[0x32] = rnd.choice((2, 2, 0xFF))
    row[0x34:0x54] = bytes(rnd.choice((0, 0, rnd.randrange(256))) for _ in range(32))
    w.write(CHALLENGES, bytes(row))


def game_types(w, rnd):
    names = (b"tdm", b"dom", b"hctdm", b"")
    hashes = []
    for n in names:
        h = 0x1505
        for c in n:
            h = 33 * h + c & 0xFFFFFFFF
        hashes.append(h)
    table = bytearray(0x184)
    count = rnd.choice((0, 1, 5, 32))
    for i in range(32):
        struct.pack_into("<III", table, 12 * i, rnd.choice(hashes + [1, 2, 3, 4]), rnd.choice(hashes + [1, 2, 3, 4]),
                         rnd.choice((0, 1, 2, 3, 3, 3)) | rnd.choice((0, 4)) | rnd.randrange(6) << 3)
    struct.pack_into("<i", table, 0x180, count)
    w.write(GAMETYPES, bytes(table))


def type_table(w, rnd):
    game_types(w, rnd)
    U.table(w, rnd)
    w.write(U.CELLS + 0x10, struct.pack("<Q", U.CELLTEXT + 0x100))
    w.write(U.CELLTEXT + 0x100, b"a game type with a name that is longer than the sixty-four bytes there are\0")
    w.u64(GAME_TABLE, rnd.choice((0, U.TABLE, U.TABLE)))
    S["table"] = U.TABLE


name_of = lambda rnd: rnd.choice((b"tdm\0", b"DOM\0", b"hcTDM\0", b"\0", b"koth\0", 0))
OUT = ("q", OBJECTS + 0x800)
KEYS = {"LiveStats_GetIntPlayerStat": lambda mu: S["rnd"].choice((0, 3, 100, 0xFFFFFFFF))}
LOGIN = {"LiveStats_CanPerformStatOperation": lambda mu: S["rnd"].random() < 0.85,
         "LiveStorage_StatsReadyToWrite": lambda mu: S["rnd"].random() < 0.85}

# Branches the inputs can't reach, each the second of two tests of the same thing: 14059122C (the state's member is
# there), 14059211F and 140599DC2 (the argument is), 1405982CF (the item is valid), 1405A1D33 and 1405A1D50 ("hc" fits)
CASES = [
    stat("LiveStats_GetStat", ddl="v", more=states(), fakes=LOGIN, seeds=600, calls={"DDL_ReadValueInternal": "i:qiqq"},
         inputs=lambda rnd, a: [controller(rnd), ("q", rnd.choice((0,) + (STATE,) * 9)), location(rnd), ("q", rnd.choice((0,) + (OBJECTS + 0x300,) * 9))]),
    stat("LiveStats_GetIntPlayerStatFromBuffer", ddl="lv", stats=False, inputs=lambda rnd, a: [word(rnd), buffer(rnd)]),
    stat("LiveStats_GetIntPlayerStat", inputs=lambda rnd, a: [controller(rnd), word(rnd)]),
    stat("LiveStats_GetIntPlayerStatByGameType", ddl="lv", inputs=lambda rnd, a: [controller(rnd), word(rnd), word(rnd)]),
    stat("LiveStats_SetIntPlayerStat", ddl="ls", inputs=lambda rnd, a: [controller(rnd), word(rnd), a[2]]),
    stat("LiveStats_GetIntPlayerBackupStatByKey", inputs=lambda rnd, a: [controller(rnd), rnd.randrange(40)]),
    stat("LiveStats_SetDInt64Stat", ddl="q", more=states(), fakes=LOGIN,
         inputs=lambda rnd, a: [controller(rnd), ("q", STATE), ("q", rnd.getrandbits(64))]),
    stat("LiveStats_StatAddByNameCmd", stats=False, more=command((WORDS, U.NUMBERS)), fakes={**KEYS, **LOGIN}),
    stat("LiveStats_StatGetByNameInDvarCmd", stats=False, more=command((WORDS, WORDS)), fakes={**KEYS, **LOGIN}),
    stat("LiveStats_GetLastGameWeaponStat", ddl="mr", stats=False, seeds=600,
         inputs=lambda rnd, a: [buffer(rnd), buffer(rnd), word(rnd), rnd.randrange(-1, 256)]),
    stat("LiveStats_GameHistory_IncCompletionStat", ddl="mvS",
         inputs=lambda rnd, a: [controller(rnd), word(rnd), word(rnd), word(rnd)]),
    stat("LiveStats_GameHistory_MoveToCurrentHistory", ddl="mrv", stats=False, seeds=700, bits=(0, 1, 5, 9),
         inputs=lambda rnd, a: [buffer(rnd), OUT, ("q", OBJECTS + 0x900)]),
    stat("LiveStats_GameHistory_MoveToHistory", ddl="mv", stats=False,
         inputs=lambda rnd, a: [buffer(rnd), word(rnd), OUT, rnd.randrange(-1, 32)]),
    stat("LiveStats_Probation_GetProbationQuitTypeCost", stats=False, imports={ATOF: (atof, 1)}, seeds=200,
         more=dvars(0x1425A1CB8, 0x1425A1CA0, 0x1425A1BB0, 0x1425A1C70, 0x1425A1C68, 0x1425A1D08, floats=True),
         inputs=lambda rnd, a: [MODES(rnd), OUT]),
    # a state without a member would fault: the original reads the array's size without a test
    stat("LiveStats_Probation_MoveToMatchHistory", ddl="mv", inputs=lambda rnd, a: [
        controller(rnd), word(rnd), OUT, ("q", OBJECTS + 0x900), ("q", OBJECTS + 0x910)]),
    stat("LiveStats_Probation_ForgiveProbation", ddl="ms", more=also(dvars(0x1425A1D40, 0x1425A1D50), probation),
         fakes={"LiveStats_GameHistory_MoveToHistory": history},
         inputs=lambda rnd, a: [controller(rnd), MODES(rnd), OUT, ("q", OBJECTS + 0x200), ("q", OBJECTS + 0x210)]),
    stat("LiveStats_SetLobbyPopup", ddl="mt", inputs=lambda rnd, a: [controller(rnd)]),
    stat("LiveStats_StoreOriginalValues", ddl="v", stats=False, more=deltas, seeds=200,
         inputs=lambda rnd, a: [0, buffer(rnd)]),
    stat("LiveStats_ResetWeaponChallenges", ddl="mw", more=challenge_items, seeds=60, calls={"CL_GetChallengeStatName": "s:qi"},
         inputs=lambda rnd, a: [controller(rnd), word(rnd), b"challengeValue\0", ("q", CHALLENGES)]),
    stat("LiveStats_IncrementPlayerLeanMatchesCount", ddl="mrs", bits=(0, 1, 0xFFFE, 0xFFFF, 0x10000, 0xFFFFFFFF),
         inputs=lambda rnd, a: [controller(rnd)]),
    stat("LiveStats_StatReadDDLCommand", ddl="v", more=also(schema, command((WORDS, WORDS))), seeds=600,
         calls={"DDL_GetStateForCmdPath": "i:xii"}, fakes={"DDL_GetStateForCmdPath": cmd_path, **LOGIN},
         inputs=lambda rnd, a: [rnd.randrange(3), location(rnd)]),
    stat("LiveStats_StatWriteDDLCmdInternal", ddl="V", seeds=600,
         more=also(schema, command((WORDS, WORDS)), lambda w, rnd: w.write(STRINGS, b"localized\0".ljust(0x11, b"\0"))),
         calls={"DDL_GetStateForCmdPath": "i:xii"},
         fakes={"DDL_GetStateForCmdPath": cmd_path, "SEH_LocalizeTextMessage": localized, **LOGIN},
         inputs=lambda rnd, a: [rnd.randrange(2), rnd.randrange(2)]),
    stat("LiveStats_ClearCustomClassWarning", ddl="mV", more=states(CAC), inputs=lambda rnd, a: [controller(rnd)]),
    stat("LiveStats_CheckClassVersion", ddl="mr", more=also(states(CAC), dvars(0x1425A1B38)), seeds=600, bits=(0, 1, 2, 3, 7),
         inputs=lambda rnd, a: [controller(rnd)]),
    stat("LiveStats_GetClanTagFeature", ddl="mr", fakes=LOGIN, inputs=lambda rnd, a: [controller(rnd)]),
    stat("LiveStats_GetXp", ddl="r", more=states(RANKXP), inputs=lambda rnd, a: [controller(rnd)]),
    stat("LiveStats_WriteXUIDToStats", ddl="m", stats=False, calls={"LiveStats_SetDInt64Stat": "v:ixq"},
         fakes={"LiveStats_SetDInt64Stat": lambda mu: log(mu.mem_read(reg(mu, RDX), 0x18))},
         more=lambda w, rnd: [w.u64(USERS + 0x1170 * i + 0x1140, rnd.choice((0, 5, 1 << 50 | i))) for i in range(-1, 3)],
         inputs=lambda rnd, a: [controller(rnd)]),
    stat("LiveStats_ReadXUIDFromStatsBuffer", ddl="mQ", stats=False, inputs=lambda rnd, a: [buffer(rnd)]),
    stat("LiveStats_ReadXUIDFromStats", inputs=lambda rnd, a: [controller(rnd)]),
    stat("LiveStats_SetDemonwareFlag", ddl="ms", inputs=lambda rnd, a: [controller(rnd), rnd.randrange(-1, 5), a[2]]),
    stat("LiveStats_DoSecurityChecksCmd", stats=False, seeds=2),
    stat("LiveStats_PrestigeAddCACCmd", seeds=100),
    stat("LiveStats_MoveToGameTypeStatPath", ddl="m", stats=False, strings=(None, "kills", "stat"),
         inputs=lambda rnd, a: [OUT, word(rnd), word(rnd), rnd.randrange(-1, 65)]),
    stat("LiveStats_MoveToWeaponStatPath", ddl="m", stats=False, inputs=lambda rnd, a: [OUT, rnd.randrange(-1, 256), word(rnd), word(rnd)]),
    stat("LiveStats_MoveToAttachmentStatPath", ddl="m", stats=False, more=lambda w, rnd: [
        w.u64(0x140D31F50 + 8 * i, STRINGS + 0x10 * (i & 3)) for i in range(31)] + [w.write(STRINGS, b"attachment\0".ljust(0x41, b"\0"))],
         inputs=lambda rnd, a: [OUT, rnd.choice((0, 1, 5, 29, 30, 30)), word(rnd), word(rnd)]),
    stat("LiveStats_MoveToGroupStatPath", ddl="m", stats=False, more=U.name_tables,
         inputs=lambda rnd, a: [OUT, rnd.choice((-1, 0, 5, 19, 20)), word(rnd), word(rnd)]),
    stat("LiveStats_SetMOTDViewedCmd", ddl="li", more=command((U.NUMBERS,)), imports=TIME),
    stat("LiveStats_GetGameTypeIndex", stats=False, more=game_types, imports=U.TOLOWER,
         inputs=lambda rnd, a: [name_of(rnd), rnd.randrange(2)]),
    stat("LiveStats_GetGameTypeIndexFromRef", stats=False, more=game_types, imports=U.TOLOWER,
         inputs=lambda rnd, a: [name_of(rnd)]),
    # the skipped inputs have no table
    stat("LiveStats_GetGameTypeName", stats=False, more=type_table, ret="cstr", calls={"StringTable_GetAsset": "v:sq"},
         fakes={"StringTable_GetAsset": U.FACTION_FAKES["StringTable_GetAsset"]},
         inputs=lambda rnd, a: [rnd.randrange(-1, 66)]),
]
