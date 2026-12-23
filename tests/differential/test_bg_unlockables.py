"""bgame/bg_unlockable_items*.cpp, bg_emblems.cpp, bg_animstatedef.cpp, bg_faction.cpp, bg_clientfields.cpp and the LUI
functions over them (Store MP), with auto() (its docstring has the method) and state made for them here.

- DDL_MoveTo is replaced by one that leaves a made-up position: mostly a value that can be read, otherwise one that
  can't for each of the reasons the inlined DDL_GetUInt and DDL_SetUInt test (no member, a structure, past the end, a
  negative offset, too many bits). The path it is given is written to LOG, and so compared, name by name.
- LOG also takes what a pointer to a caller's local points to when it is passed on (a CACRoot, a ddlState_t), and
  16-bit arguments, whose register's upper half means nothing.
- EmblemSet, the command line, string tables and the parser's state are placed in the harness's objects region; the
  item, challenge and weapon option tables are the exe's own, filled in around the index an input uses.
"""
import functools
import random
import struct

from unicorn import x86_const as X

from auto import POOL, _image, auto
from harness import OBJECTS, TLS_BLOCK
from store_globals import store_build

# the addresses below are Store MP's; Zombies' and Campaign's are shown to be the same code (tools/match/twins.py)
auto = functools.partial(auto, builds=["t6mp_msstore"])

MEMBERS, DDL, DVARS, TEXT, LOG = (OBJECTS + o for o in (0x80000, 0x81000, 0x82000, 0x83000, 0x90000))
VALUES, CMDARGS, ARGV, ARGTEXT = (OBJECTS + o for o in (0xA0000, 0xA1000, 0xA5000, 0xA6000))
PARSE, TABLE, CELLS, CELLTEXT, HEAP, LUA, LUASTACK, STRINGS = (
    OBJECTS + o for o in (0xB0000, 0xB8000, 0xB9000, 0xBA000, 0xC0000, 0xE0000, 0xE1000, 0xF0000))
EMBLEMS = OBJECTS + 0x100000
GUNROWS = OBJECTS + 0x130000
RCX, RDX, R8, R9, RSP = (getattr(X, f"UC_X86_REG_{r}") for r in ("RCX", "RDX", "R8", "R9", "RSP"))

UPLOAD, EMBLEM_SET, FLUSH, BG_COUNT, LOOKUPS = 0x1425A1F48, 0x144391668, 0x140D2D664, 0x1443AF1E8, 0x1443AF1F0
ITEMS, CHALLENGES, SESSION, GAME = 0x1443B2110, 0x143C26390, 0x143ED9A14, 0x143ED8224
OPTION_COUNTS, OPTIONS, OPTION_CHECK, OPTION_RESULT = 0x1443BEF48, 0x1443C00C0, 0x14265D078, 0x14265D0A0
LOADOUT_NAMES, GROUP_NAMES = 0x140D2E920, 0x140D2E7B0
SCR_MEM_TREE, DEFS, AI_INDEX = 0x142275610, 0x143BFA140, 0x143BFA200

S = {}  # the run's own: rnd (the same draws in both runs), w (the writer), counters

# (size in bits, elements, type): a value that can be read or written, then ones that can't
GOOD = [(8, 1, 0), (32, 1, 2), (1, 1, 0), (96, 6, 1), (64, 2, 3), (16, 1, 7), (12, 1, 10)]
BAD = [(33, 1, 2), (0, 1, 2), (-8, 1, 2), (3, 8, 2), (8, 1, 8), (8, 1, 9)]
DDL_SIZE = 5000


def reg(mu, r):
    return mu.reg_read(r)


def put(va, data):
    """A write by a function that is replaced (compared when it is outside the stack)."""
    S["w"].m.program_write(va, data)


def log(data):
    put(LOG + S["log"], bytes(data).ljust(-len(data) % 8 + len(data), b"\0"))
    S["log"] += (len(data) + 15) & ~7


def text(mu, va):
    return bytes(S["w"].m.read_cstr(va)) if va else b"<null>"


def state(rnd):
    """A ddlState_t DDL_MoveTo leaves."""
    offset, member = rnd.choice((0, 5, 1000, DDL_SIZE - 1)), rnd.randrange(len(GOOD))
    r = rnd.random()
    if r < 0.05:
        member = None
    elif r < 0.2:
        member = len(GOOD) + rnd.randrange(len(BAD))
    elif r < 0.25:
        offset = DDL_SIZE + rnd.randrange(2)
    elif r < 0.3:
        offset = -rnd.randrange(1, 9)
    return struct.pack("<iiQQ", offset, rnd.randrange(-1, 9), 0 if member is None else MEMBERS + 0x30 * member, DDL)


def move_to(mu):
    rnd, depth, sp = S["rnd"], reg(mu, R8) & 0xFFFFFFFF, reg(mu, RSP)
    names = [reg(mu, R9)] + [struct.unpack("<Q", bytes(mu.mem_read(sp + 0x28 + 8 * i, 8)))[0] for i in range(depth - 1)]
    log(b"/".join(text(mu, n) for n in names))
    if rnd.random() < 0.08:
        return 0
    put(reg(mu, RDX), state(rnd))
    return rnd.choice((1, 1, 2, -1))


def va(mu):
    fmt, arg = text(mu, reg(mu, RCX)), reg(mu, RDX)
    if b"%d" in fmt:
        arg = arg & 0xFFFFFFFF
        out = fmt.replace(b"%d", b"%d" % (arg - (arg >> 31 << 32)))
    else:
        out = fmt.replace(b"%s", text(mu, arg))
    S["va"] += 1
    at = TEXT + 0x100 * S["va"]
    put(at, out + b"\0")
    return at


def set_int(mu):
    log(mu.mem_read(reg(mu, RCX), 0x18))
    return S["rnd"].randrange(3)


def write_if_changed(mu):
    return S["rnd"].choice((-1, 0, 1))


def read_bits(mu):
    return S["rnd"].choice(S["bits"])


STATS = {"LiveStorage_VerifyStatsPresent": "b:iissi", "LiveStorage_GetStatsBufferWithCaller": "q:iib"}
MOVE_CALLS, MOVE_FAKES = {"DDL_MoveTo": "i:qxi"}, {"DDL_MoveTo": move_to}
READ_CALLS, READ_FAKES = {"DDL_Buffer_ReadBits": "i:qii"}, {"DDL_Buffer_ReadBits": read_bits}
VA = {"va": va}


def dvar(w, rnd, pointer, at):
    """A bool dvar as read inline: none, a bool, or another type by its text."""
    kind = rnd.randrange(5)
    w.write(at, struct.pack("<QQiIi", 0, 0, 0, 0, 1 if kind < 3 else 8))
    w.write(at + 0x20, struct.pack("<Q", rnd.randrange(2) if kind < 3 else at + 0x60))
    w.write(at + 0x60, rnd.choice((b"0", b"1", b"-7", b"")) + b"\0")
    w.u64(pointer, 0 if kind == 0 else at)


def base(more=None, bits=(0, 0, 1, 2, 7, 100, 0xFFFFFFFF)):
    def setup(w, rnd):
        S.clear()
        S.update(rnd=random.Random(rnd.random()), w=w, log=0, va=0, bits=bits)
        for i, (size, count, kind) in enumerate(GOOD + BAD):
            w.write(MEMBERS + 0x30 * i, struct.pack("<QiiiiIIIiii", 0, size, 0, kind, 0, 0, 0, 0, count, 0, 0))
        w.write(DDL, struct.pack("<ii", 1, DDL_SIZE))
        dvar(w, rnd, UPLOAD, DVARS)
        w.u32(SESSION, rnd.randrange(16))
        w.u32(GAME, rnd.choice((0, 0, 1 << rnd.randrange(7), 0x20, rnd.randrange(128))))
        if more:
            more(w, rnd)
    return setup


def case(name, args=None, more=None, bits=(0, 0, 1, 2, 7, 100, 0xFFFFFFFF), stats=False, ddl="", calls=None, fakes=None,
         inputs=None, seeds=300, **kw):
    """auto() with the parts above; ddl: which of DDL_MoveTo and DDL_Buffer_ReadBits it calls (m, r); inputs(rnd, args) can replace an input's arguments."""
    c = auto(name, args, setup=base(more, bits), seeds=seeds,
             calls={**(STATS if stats else {}), **(MOVE_CALLS if "m" in ddl else {}),
                    **(READ_CALLS if "r" in ddl else {}), **(calls or {})},
             fakes={**(MOVE_FAKES if "m" in ddl else {}), **(READ_FAKES if "r" in ddl else {}), **(fakes or {})}, **kw)
    if inputs:
        for i, one in enumerate(c["inputs"]):
            one["args"] = inputs(random.Random(f"{name} {i} inputs"), one["args"])
    return c


# ---- unlockable items ----------------------------------------------------------------------------------------------
ITEM_INDEX = (-2, -1, 0, 1, 7, 129, 200, 255, 255, 256, 300)


def item(more=None):
    """The item table's records at the indices the inputs use."""
    def setup(w, rnd):
        for i in {i for i in ITEM_INDEX if i < 256} - {-1}:
            level, plevel = rnd.choice((-1, 0, 1, 5, 60)), rnd.choice((-1, -1, 0, 0, 1, 5))
            rec = bytearray(0x98)
            struct.pack_into("<hhhhbbbB", rec, 0, i, 0, 0, 0, level, plevel, 0, rnd.choice((0, 4, 4, 5, 0xFF, 0xFB)))
            struct.pack_into("<bBB", rec, 0xD, rnd.choice((-1, 0, 1, 3)), 0, 0)
            rows = rnd.choice((0, 0, 1, 2, 4))
            at = GUNROWS + 0x100 * (i & 0x1FF)
            struct.pack_into("<Q", rec, 0x20, at if rows or rnd.random() < 0.3 else 0)
            for r in range(rows):
                w.write(at + 8 * r, struct.pack("<HHBBBB", rnd.choice((0, 1, 100, 0x8001, 0xFFFF)), 0, 0, 0, i & 0xFF, 0))
            w.write(at + 8 * rows, struct.pack("<HHBBBB", 0xFFFF, 0, 0, 0, i + 1 & 0xFF, 0))
            w.write(ITEMS + 8 + 0x98 * i, bytes(rec))
        if more:
            more(w, rnd)
    return setup


def item_args(at, controllers=(0, 0, 0, 1, -1, 3)):
    def inputs(rnd, args):
        args = list(args)
        args[at] = rnd.choice(ITEM_INDEX)
        if at == 1 and not isinstance(args[0], tuple):
            args[0] = rnd.choice(controllers)
        return args
    return inputs


def buffer_args(rnd, args):
    return [("q", rnd.choice((0, POOL, POOL + 0x40, POOL + 0x100))), rnd.choice(ITEM_INDEX)]


def plevel(mu):
    return S["rnd"].choice((0, 1, 1, 2, 3, 15, 0xFFFFFFFF))


def xp(mu):
    return S["rnd"].choice((0, 1, 99, 100, 0x8000, 0x8001, 0xFFFF, 0x10000, 0xFFFFFFFF))


KEYS = {"LiveStats_GetIntPlayerStatFromBuffer": plevel}

CASES = [
    case("BG_UnlockablesIsMaxLevelFromBuffer", more=item(), inputs=buffer_args,
         fakes={"BG_UnlockablesGetGunPLevelFromBuffer": plevel, "BG_UnlockablesGetGunXPFromBuffer": xp}),
    case("BG_UnlockablesGetGunXPFromBuffer", ddl="mr", fakes=VA, inputs=buffer_args),
    case("BG_UnlockablesGetGunPLevelFromBuffer", ddl="mr", fakes=VA, inputs=buffer_args),
    case("BG_UnlockablesIsItemLockedFromBuffer", more=item(), inputs=buffer_args, seeds=500,
         fakes={**KEYS, "CL_GetRankForXp": lambda mu: S["rnd"].choice((0, 1, 4, 5, 60, 0xFFFFFFFF))}),
    case("BG_UnlockablesIsItemLocked", stats=True, more=item(), inputs=item_args(1)),
    case("BG_UnlockablesIsItemNew", stats=True, ddl="mr", more=item(), inputs=item_args(1), seeds=900, fakes={
        **VA, "BG_UnlockablesIsItemLocked": lambda mu: S["rnd"].random() < 0.15,
        "LiveStorage_StatsReadyToWrite": lambda mu: S["rnd"].random() < 0.85}),
    case("BG_UnlockablesClearItemNew", stats=True, ddl="m", more=item(), inputs=item_args(1), seeds=500, fakes={
        **VA, "BG_UnlockablesIsItemNew": lambda mu: S["rnd"].random() < 0.85,
        "DDL_WriteUIntValueIfChanged": write_if_changed}),
    case("BG_UnlockablesSetItemPurchased", stats=True, ddl="m", fakes={**VA, "DDL_SetInt": set_int},
         calls={"DDL_SetInt": "i:xiq"}, inputs=item_args(1)),
    case("BG_UnlockablesIsItemAttachmentLocked", stats=True, inputs=item_args(1)),
    case("BG_UnlockablesSpendPrestigeToken", ddl="m", seeds=600, fakes={
        **VA, **KEYS, "BG_UnlockablesIsPrestigeTokenSpent": lambda mu: S["rnd"].random() < 0.2,
        "DDL_WriteUIntValueIfChanged": write_if_changed},
        inputs=lambda rnd, args: [("q", rnd.choice((0, POOL, POOL, POOL + 0x40))), rnd.randrange(3)]),
    case("BG_UnlockablesGetCurrentUnlocks", stats=True, ddl="mr", inputs=lambda rnd, args: [
        rnd.randrange(-1, 4), rnd.choice((0, 7, -1, 10, 109, -40, 2147483647, -2147483648, rnd.randrange(1 << 31)))]),
]


# ---- challenges ----------------------------------------------------------------------------------------------------
def challenge(w, rnd, row, flags=None):
    """The challenge table's row: its stat, amount, type and flags."""
    rec = bytearray(0x58)
    struct.pack_into("<QiI", rec, 0, rnd.choice((0, STRINGS, STRINGS)), 0, rnd.choice((0, 1, 2, 100, 0xFFFFFFFF)))
    rec[0x19] = rnd.choice((0, 1, 2, 3, 4, 5, 0xFF))
    rec[0x33] = rnd.choice((0, 0, 1, 2, 4, 6, 8, 8, 9, 10, 12, rnd.randrange(256))) if flags is None else flags
    w.write(CHALLENGES + 0x58 * row, bytes(rec))
    return CHALLENGES + 0x58 * row


INDICES = (0, 1, 5, 1023, 1024, 0xFFFF)  # a lookup's challengeIndex
ROWS = {0: 0, 1: 1023, 5: 7, 1023: 512}


def challenges(w, rnd):
    w.write(STRINGS, b"kills_with\0")
    for index, row in ROWS.items():
        w.write(CHALLENGES + 0x16190 + 2 * index, struct.pack("<h", rnd.choice((row, row, row, -1))))
        challenge(w, rnd, row)


def lookup_args(rnd, args):
    return [rnd.randrange(-1, 3), ("q", rnd.choice((0,) + (OBJECTS + 0x100,) * 9)), rnd.randrange(2)]


def one_lookup(w, rnd):
    challenges(w, rnd)
    w.write(OBJECTS + 0x100, struct.pack("<HBB", rnd.choice(INDICES), rnd.choice((0, 7, 200, 255)), 0xAA))


def stat_path(mu):
    """BG_UnlockablesGetStatPathForChallenge into the caller's local."""
    if S["rnd"].random() < 0.15:
        return 0
    put(reg(mu, RCX), state(S["rnd"]))
    return 1


def emblem_set(w, rnd):
    """An EmblemSet of few icons and backgrounds, and what challenges lock them."""
    w.u64(EMBLEM_SET, EMBLEMS)
    icons, backgrounds, lookups = rnd.randrange(7), rnd.randrange(7), rnd.randrange(7)
    w.u32(EMBLEMS + 0x4A0, icons)
    w.u32(EMBLEMS + 0xC4A8, backgrounds)
    w.u32(EMBLEMS + 0x13170, lookups)
    small = (-1, 0, 0, 1, 2, 5)
    for i in range(12):
        w.write(EMBLEMS + 0x4A8 + 0x30 * i, struct.pack("<QQfiiiiiHH", 0, STRINGS + 0x100 + 0x10 * i, 0.0, *(
            rnd.choice(small) for _ in range(5)), 0, 0))
        w.write(EMBLEMS + 0xC4B0 + 0x30 * i, struct.pack("<QQiiiiiHxxii", 0, STRINGS + 0x200 + 0x10 * i, *(
            rnd.choice(small) for _ in range(5)), 0, rnd.choice((-1, -1, -1, 0, 3)), 0))
        w.write(EMBLEMS + 0x13174 + 2 * i, struct.pack("<h", rnd.choice((-1, i, 300, 2))))
        w.write(STRINGS + 0x100 + 0x10 * i, b"icon %d\0" % i)
        w.write(STRINGS + 0x200 + 0x10 * i, b"background %d\0" % i)
    for i in range(-3, 12):
        for at in (LOOKUPS, LOOKUPS + 0x1000):
            w.write(at + 4 * i, struct.pack("<HBB", rnd.choice(INDICES), rnd.choice((0, 7, 255)), 0))


def emblems_and_challenges(w, rnd):
    challenges(w, rnd)
    emblem_set(w, rnd)


def emblem_id(rnd):
    return rnd.choice((-3, -1, 0, 1, 2, 3, 4, 5, 6, 7, 0x10002, 0x1FFFF))


def emblem_args(rnd, args):
    return [rnd.randrange(-1, 4), emblem_id(rnd)] + [rnd.randrange(2) for _ in args[2:]]


def seldom(mu):
    return S["rnd"].random() < 0.3


LOCKED = {**VA, "BG_UnlockablesEmblemOrBackingLockedByChallenge": seldom, "DDL_WriteUIntValueIfChanged": write_if_changed}

CASES += [
    case("BG_UnlockablesGetStatPathForChallenge", "qqi", ret="int", ddl="m", strings=(None, "kills", "stat"),
         more=lambda w, rnd: (w.write(STRINGS, b"kills_with\0"), challenge(w, rnd, 3)),
         inputs=lambda rnd, args: [("q", OBJECTS + 0x800), ("q", rnd.choice((0,) + (CHALLENGES + 0x58 * 3,) * 9)), rnd.randrange(-1, 300)]),
    case("BG_UnlockablesEmblemOrBackingLockedByChallenge", stats=True, ddl="r", more=one_lookup, seeds=1500, inputs=lookup_args,
         calls={"BG_UnlockablesGetStatPathForChallenge": "i:xqi"},
         fakes={"BG_UnlockablesGetStatPathForChallenge": stat_path}),
    case("BG_UnlockablesEmblemLockedByChallenge", stats=True, ddl="mr", more=emblems_and_challenges, seeds=1500,
         inputs=emblem_args, bits=(0, 0, 0, 1), fakes=LOCKED),
    case("BG_UnlockablesEmblemBackingLockedByChallenge", stats=True, ddl="mr", more=emblems_and_challenges, seeds=1500,
         inputs=emblem_args, bits=(0, 0, 0, 1), fakes=LOCKED),
]

# ---- weapon options ------------------------------------------------------------------------------------------------
OPTION_INDEX = (-1, 0, 1, 11, 12, 20, 21)


def options(w, rnd):
    w.write(OPTION_COUNTS, struct.pack("<6i", 1, 2, 3, 4, 5, rnd.choice((6, 6, 6, -4))))  # 21 or 11 of them
    for i in OPTION_INDEX:
        w.write(OPTIONS + 0x40 * i + 0x33, bytes([rnd.choice((0, 0x7F, 0x80, 0x82, 0xFF))]))
        w.write(OPTIONS + 0x40 * i + 0x38, bytes([rnd.choice((0, 1, 1, 1))]))
    dvar(w, rnd, OPTION_CHECK, DVARS + 0x100)
    dvar(w, rnd, OPTION_RESULT, DVARS + 0x200)


CASES.append(case(
    "BG_UnlockablesItemOptionLocked", stats=True, more=options, seeds=900,
    inputs=lambda rnd, args: [rnd.randrange(-1, 4), rnd.choice(ITEM_INDEX), rnd.choice(OPTION_INDEX)],
    fakes={"BG_UnlockablesItemOptionLockedByChallenge": seldom, "Com_IsDedicatedServer": seldom,
           "LiveElite_IsAvailable": lambda mu: S["rnd"].random() < 0.8,
           "BG_UnlockablesGetGunPLevelFromBuffer": plevel, "BG_GetWeaponOptionUnlockPLevel": plevel}))


# ---- emblems -------------------------------------------------------------------------------------------------------
def counted(w, rnd):
    emblem_set(w, rnd)
    for i in range(-1, 4):
        w.write(BG_COUNT + 8 * i, struct.pack("<Ii", rnd.choice((3, 4)), rnd.randrange(50)))
    w.u32(FLUSH, 4)


def short_id(result):
    """A replaced function (controller, short id): the id's 16 bits are compared."""
    def fake(mu):
        log(struct.pack("<H", reg(mu, RDX) & 0xFFFF))
        return result()
    return fake


def purchased():
    # now and then the set changes under the count: its loop checks the number of backgrounds again
    if S["rnd"].random() < 0.1:
        put(EMBLEMS + 0x13170, struct.pack("<i", 2))
    return S["rnd"].randrange(2)


def results(mu):
    put(OBJECTS + 0x1000 + 0x10, struct.pack("<i", S["rnd"].choice((-1, 0, 1, 2, 5))))
    return OBJECTS + 0x1000


SMALL = {"BG_EmblemsGetPurchasedBackgroundCount": lambda mu: S["rnd"].choice((0, 1, 2, 5)),
         "LiveStats_GetIntPlayerStat": lambda mu: S["rnd"].choice((0, 0, 1, 2, 5, 0xFFFFFFFF))}

CASES += [
    case("BG_EmblemsGetPurchasedLayerCount", stats=True, ddl="mr"),
    case("BG_EmblemsGetIconDesc", more=emblem_set, ret="cstr", inputs=emblem_args, calls={"BG_EmblemsGetResults": "q:iii"},
         fakes={"BG_EmblemsGetResults": results}),
    # 140611FC8: a second test of the id's range, where the first has just failed
    case("BG_EmblemsIsIconLocked", more=emblem_set, inputs=emblem_args, seeds=500, fakes={
        "LiveStats_GetIntPlayerStat": SMALL["LiveStats_GetIntPlayerStat"], "BG_UnlockablesEmblemLockedByChallenge": seldom,
        "CL_GetRankForXp": lambda mu: S["rnd"].choice((0, 1, 2, 5))}),
    case("BG_EmblemsIsIconPurchased", stats=True, ddl="mr", more=emblem_set, inputs=emblem_args, seeds=500,
         calls={"BG_EmblemsIsIconLocked": "b:ix"}, fakes={**VA, "BG_EmblemsIsIconLocked": short_id(lambda: seldom(None))}),
    case("BG_EmblemsCheckEmblemAndBackingUnlocks", more=emblem_set, seeds=100),
    case("BG_EmblemsGetPurchasedBackgroundCount", more=counted, inputs=lambda rnd, args: [rnd.randrange(-1, 4)],
         calls={"BG_EmblemsIsBackgroundPurchased": "b:ix"}, fakes={"BG_EmblemsIsBackgroundPurchased": short_id(purchased)}),
    case("BG_EmblemsIsBackgroundClassified", more=emblem_set, inputs=emblem_args, seeds=500, fakes=SMALL),
    case("BG_EmblemsIsBackgroundPurchased", stats=True, ddl="mr", more=emblem_set, inputs=emblem_args, seeds=900, fakes=VA),
]


# ---- loadouts and the console commands -----------------------------------------------------------------------------
def command(words):
    """The command line the thread's value table points to: argc from none to all of them."""
    def setup(w, rnd):
        argv = [b"command"] + [rnd.choice(options) for options in words]
        w.write(TLS_BLOCK + 0xB0, struct.pack("<Q", VALUES))
        w.write(VALUES, struct.pack("<QQQQQ", 0, 0, 0, 0, CMDARGS))
        nesting = rnd.randrange(3)
        w.u32(CMDARGS, nesting)
        w.u32(CMDARGS + 0xA8 + 4 * nesting, rnd.choice((len(argv),) * 4 + tuple(range(len(argv) + 2))))
        w.u64(CMDARGS + 0xC8 + 8 * nesting, ARGV)
        for i, word in enumerate(argv + [b"extra"]):
            if word is not None:
                w.write(ARGTEXT + 0x40 * i, word + b"\0")
            w.u64(ARGV + 8 * i, 0 if word is None else ARGTEXT + 0x40 * i)
        w.write(ITEMS + 0xA538, struct.pack("<44h", *(rnd.choice((-1, i, 0x7FFF, 0)) for i in range(44))))
        name_tables(w, rnd)
    return setup


NUMBERS = (b"0", b"3", b"12", b"-1", b"-1", b"abc", b"14")
SLOTS = (b"primary", b"PrimaryAttachment2", b"killstreak4", b"KNIFECAMO", b"nothing", b"", None)
GROUPS = (b"weapon_smg", b"WEAPON_LMG", b"killstreak", b"CLASS_CUSTOM_SMG", b"", None)


def cac_root(mu):
    """BG_UnlockablesGetLocalCACRoot: the result goes where the hidden first argument says."""
    put(reg(mu, RCX), struct.pack("<QQ", S["rnd"].choice((0, POOL)), POOL + 0x100))
    return reg(mu, RCX)


def equip(mu):
    log(mu.mem_read(reg(mu, RCX), 0x10))


def loadout_item(mu):
    equip(mu)
    return S["rnd"].choice((0, 1, 5, 0xFFFFFFFF))


def copy(mu):
    log(mu.mem_read(reg(mu, RCX), 0x18))
    log(mu.mem_read(reg(mu, RDX), 0x18))
    return S["rnd"].randrange(2)


def sort(m, mu):
    log(struct.pack("<QQQQ", *(reg(mu, r) for r in (RCX, RDX, R8, R9))))


# the special properties' item (its third argument) isn't read by the Store's function, nor set by the original's callers
ROOT_CALLS = {"BG_UnlockablesGetLocalCACRoot": "q:xii"}
SLOT_CALLS = {"BG_UnlockablesGetLoadoutItem": "i:xii", "BG_UnlockablesSetLoadoutItem": "v:xiii",
              "BG_UnlockablesEquipClassSpecialPropertiesToSlot": "v:xixs"}
SLOT_FAKES = {"BG_UnlockablesGetLoadoutItem": loadout_item, "BG_UnlockablesSetLoadoutItem": equip,
              "BG_UnlockablesEquipClassSpecialPropertiesToSlot": equip}


def name_tables(w, rnd):
    """The slot and group names, which auto() fills with made-up values: the exe's own, now and then with a gap."""
    img = _image(store_build())
    for at, count in ((LOADOUT_NAMES, 44), (GROUP_NAMES, 20)):
        table = bytearray(img.mapped[at - img.base:at - img.base + 8 * count])
        for i in rnd.sample(range(count), rnd.choice((0, 0, 3))):
            table[8 * i:8 * i + 8] = bytes(8)
        w.write(at, bytes(table))


def loadout_args(rnd, args):
    name = rnd.choice(SLOTS)
    return [("q", OBJECTS + 0x100), rnd.randrange(-1, 15), rnd.choice((-1, 0, 1, 5)), 0 if name is None else name + b"\0"]


CASES += [
    case("BG_UnlockablesEquipClassToSlot", more=name_tables, inputs=loadout_args, calls=SLOT_CALLS,
         fakes=SLOT_FAKES, keep=("I_stricmp",)),
    # 14063B796, 14063B7BF: a slot past the last, and the name not found again just after it was
    case("BG_UnlockablesEquipDefaultItemToSlotCmd", more=command((NUMBERS, SLOTS)), keep=("I_stricmp",),
         calls={**ROOT_CALLS, **SLOT_CALLS}, fakes={**SLOT_FAKES, "BG_UnlockablesGetLocalCACRoot": cac_root}),
    # 14063DB8D: Cmd_Argv(2)'s "" for an argument past the last, after the count was found to be 3 or more
    case("BG_UnlockablesCopyClassCmd", more=command((NUMBERS, NUMBERS)), ddl="m", calls=ROOT_CALLS, seeds=400,
         observe={"DDL_BitwiseCopy": "xxqq"},
         fakes={**VA, "BG_UnlockablesGetLocalCACRoot": cac_root, "DDL_BitwiseCopy": copy}),
    case("BG_UnlockablesBuildItemListForGroupForWeaponTableCmd", more=command((NUMBERS,)), seeds=100),
    case("BG_UnlockablesBuildItemListForGroupNameCmd", more=command((GROUPS,)), keep=("I_stricmp",), seeds=200,
         imports={"api-ms-win-crt-utility-l1-1-0.dll!qsort": (sort, 0)}),
]


# ---- LUI -----------------------------------------------------------------------------------------------------------
def lua(w, rnd):
    w.write(LUA + 0x48, struct.pack("<QQ", LUASTACK + 0x100, LUASTACK))
    w.write(LUASTACK, bytes(rnd.randrange(256) for _ in range(0x140)))


def lua_args(rnd, args):
    return [("q", LUA)]


CASES += [
    case("LUI_CoD_LuaCall_SetClassItem@LUI", more=lua, inputs=lua_args, strings=(None, "primary", "bonuscard1"),
         calls={**ROOT_CALLS, "BG_UnlockablesEquipClassToSlot": "v:xiis"},
         fakes={"BG_UnlockablesGetLocalCACRoot": cac_root, "BG_UnlockablesEquipClassToSlot": equip}),
    case("LUI_CoD_LuaCall_GetCurrentTokens@LUI", more=lua, inputs=lua_args),
    case("LUI_CoD_LuaCall_GetItemAttachmentLocked@LUI", more=lua, inputs=lua_args),
    case("LUI_CoD_LuaCall_GetItemOptionLocked@LUI", more=lua, inputs=lua_args),
    case("GetTempString", more=lambda w, rnd: w.u32(0x144129C6C, rnd.randrange(-40, 40))),
]


# ---- animation state definitions -----------------------------------------------------------------------------------
def names(w, rnd):
    """Script strings 1 to 9, 24 bytes apart, the text 4 bytes in."""
    w.u64(SCR_MEM_TREE, OBJECTS + 0x2000)
    for i in range(1, 10):
        w.write(OBJECTS + 0x2000 + 24 * i, struct.pack("<I", rnd.randrange(1 << 32)) + b"state %d\0" % i)


def definitions(w, rnd):
    names(w, rnd)
    used = rnd.choice((0, 1, 3, 7, 8, 8))
    for i in range(8):
        w.write(DEFS + 0x18 * i, struct.pack("<QHHIQ", *((POOL + 8 * rnd.randrange(3), rnd.randrange(1, 4)) if i < used else (0, 0)), 9, 0, 0))


def parser(w, rnd):
    number = rnd.randrange(16)
    info = bytearray(0x440)
    info[:5] = b"MiXeD"
    struct.pack_into("<ii", info, 0x400, 0, rnd.randrange(1000))
    info[0x408], info[0x409] = rnd.randrange(2), rnd.randrange(2)
    struct.pack_into("<i", info, 0x428, rnd.randrange(1000))
    struct.pack_into("<Q", info, 0x430, STRINGS + 0x40)
    w.write(PARSE + 0x440 * number, bytes(info))
    w.u32(PARSE + 0x4400, number)
    for i, t in enumerate(TOKENS):
        w.write(STRINGS + 0x1000 + 0x800 * i, t + b"\0")


TOKENS = (b"Notify_Name", b"", b"DONE", b"{", b"\xC9A[z@`", b"L" * 1023, b"Long" * 260)


def parsed(mu):
    i = S["rnd"].randrange(-1, len(TOKENS))
    return 0 if i < 0 else STRINGS + 0x1000 + 0x800 * i


def tolower(m, mu):
    c = reg(mu, RCX) & 0xFFFFFFFF
    mu.reg_write(X.UC_X86_REG_RAX, c + 0x20 if 0x41 <= c <= 0x5A else c)


def next_token(mu):
    put(reg(mu, RDX), S["rnd"].choice((b"", b"{", b"{x", b"done", b"DONE", b"Done2", b"dome", b"notify_a", b"n" * 200)) + b"\0")


def parse_error(mu):
    # the third argument is there only for a message that prints one; the first call's holds nothing
    if b"'%s'" in text(mu, reg(mu, RDX)):
        log(text(mu, reg(mu, R8)))


def parse(mu):
    """BG_AnimStateDef_Parse: checks the definition it is given (every state empty, "done", with room of its own for 64
    sub-states) and fills it in. Where the states are is the caller's own business."""
    rnd, m = S["rnd"], S["w"].m
    tree, name, size, _, states = struct.unpack("<QHHIQ", bytes(mu.mem_read(reg(mu, RCX), 0x18)))
    log(struct.pack("<QHH", tree, name, size))
    recs = [struct.unpack("<HHBBHQ", bytes(mu.mem_read(states + 16 * i, 16))) for i in range(256)]
    rooms = sorted(r[5] for r in recs)
    log(b"%d %d %d" % (all(b - a >= 256 for a, b in zip(rooms, rooms[1:])), any(any(mu.mem_read(r, 256)) for r in rooms),
                       len({r[:4] for r in recs})))
    log(struct.pack("<HHBB", *recs[0][:4]))
    count = S["count"]
    for i in range(count):
        subs = rnd.choice((0, 1, 2, 64))
        m.program_write(states + 16 * i, struct.pack("<HHBB", *(rnd.randrange(1 << 16) for _ in "ab"), rnd.randrange(256), subs))
        m.program_write(recs[i][5], bytes(rnd.randrange(256) for _ in range(4 * subs)))
    m.program_write(reg(mu, RCX) + 10, struct.pack("<H", count))


def allocate(mu):
    size = reg(mu, RCX) & 0xFFFFFFFF
    log(struct.pack("<I", size))
    S["heap"] = S.get("heap", HEAP) + (size + 15 & ~15)
    return S["heap"] - (size + 15 & ~15)


RETURNS = {"Com_Error": lambda mu: None}  # what the code after it does is compared too
ALLOCATOR = 0x140636190  # any address in the exe: what is there is replaced
TOLOWER = {"api-ms-win-crt-string-l1-1-0.dll!tolower": (tolower, 0)}


def definition(w, rnd):
    w.write(OBJECTS + 0x100, struct.pack("<QHHIQ", POOL, 7, 99, 0xAAAAAAAA, 0x1234))
    w.write(0x141EF6A50, struct.pack("<H", 0x321))  # scr_const.done
    S["count"] = rnd.choice((0, 1, 2, 5, 5, 256))


CASES += [
    case("BG_AnimStateDef_ParseError", more=parser, keep=("_local_stdio_printf_options",), seeds=60,
         observe={"Com_Error": "isssi"}, fakes={"Com_GetParseThreadInfo": lambda mu: PARSE}, args="",
         inputs=lambda rnd, args: [b"zombie.asd\0", b"BG: %d of '%s' in %s, %i\0", rnd.randrange(-5, 5), b"a state\0", b"b\0", 77]),
    case("BG_AnimStateDef_Precache", more=definitions, observe={"Com_Error": "isi"}, fakes=RETURNS, inputs=lambda rnd, args: [
        rnd.randrange(32), ("q", POOL + 8 * rnd.randrange(3)), rnd.randrange(1, 4)]),
    case("BG_AnimStateDef_GetNextToken", more=parser, imports=TOLOWER, inputs=lambda rnd, args: [
        ("q", OBJECTS + 0x100), ("q", OBJECTS + 0x400), rnd.randrange(2)],
        fakes={"Com_GetParseThreadInfo": lambda mu: PARSE, "Com_ParseExt": parsed, "Com_Parse": parsed}),
    case("BG_AnimStateDef_TokenizeNotify", more=lambda w, rnd: (names(w, rnd), w.write(OBJECTS + 0x100, struct.pack(
        "<HHI", rnd.randrange(4), 5, 0)), w.write(OBJECTS + 0x200, b"file.asd\0")),
        inputs=lambda rnd, args: [("q", OBJECTS + 0x100), ("q", OBJECTS + 0x300), ("q", OBJECTS + 0x400), ("q", OBJECTS + 0x200)],
        fakes={**VA, "BG_AnimStateDef_GetNextToken": next_token, "BG_AnimStateDef_ParseError": parse_error}),
    # by hand: it calls the CRT's stack probe and memset, which auto() would replace
    {"name": "BG_AnimStateDef_Load_Internal", "ret": "void", "builds": [store_build()],
     "observe": {"BG_AnimStateDef_Parse": "x"}, "fakes": {"BG_AnimStateDef_Parse": parse, ALLOCATOR: allocate},
     "inputs": [{"args": [("q", OBJECTS + 0x100), ("q", ALLOCATOR)],
                 "setup": lambda w, i=i: base(definition)(w, random.Random(i))} for i in range(40)]},
]


# ---- factions and networked fields ---------------------------------------------------------------------------------
def table(w, rnd):
    cells = (b"0", b"255", b"128", b"-3", b"seals", b"1000000")
    for i, t in enumerate(cells):
        w.write(CELLTEXT + 0x20 * i, t + b"\0")
    w.write(TABLE, struct.pack("<QiiQQ", 0, rnd.randrange(7), rnd.randrange(5), CELLS, 0))
    w.write(CELLS, b"".join(struct.pack("<Qi4x", rnd.choice((0,) + (CELLTEXT + 0x20 * rnd.randrange(6),) * 5), 0) for _ in range(40)))
    S["table"] = rnd.choice((0,) + (TABLE,) * 11)


FACTION_CALLS = {"StringTable_GetAsset": "v:sx", "StringTable_LookupRowNumForValue": "i:qis"}
FACTION_FAKES = {"StringTable_GetAsset": lambda mu: put(reg(mu, RDX), struct.pack("<Q", S["table"])),
                 "StringTable_LookupRowNumForValue": lambda mu: S["rnd"].choice((-1, -1, 0, 1, 2, 3, 4)) & 0xFFFFFFFF}


def fields(w, rnd):
    words = (b"health", b"Health", b"origin[0]", b"worldFields[0]", b"x")
    for i, t in enumerate(words):
        w.write(STRINGS + 0x20 * i, t + b"\0")
    w.write(OBJECTS + 0x100, b"".join(struct.pack("<QiiiB3x", STRINGS + 0x20 * rnd.randrange(5), rnd.randrange(5000), 4, 8, 0)
                                      for _ in range(8)))


CASES += [
    # 1400B3C9D, the map path's `return 0` for another team, can't be reached: team is TEAM_ALLIES or TEAM_AXIS there.
    # The skipped inputs have no table (S["table"] 0), which only the team name's lookup allows for
    case("BG_GetFactionForTeam", ret="cstr", more=table, calls=FACTION_CALLS, fakes={
        **FACTION_FAKES, "Com_GametypeSettings_GetUInt": lambda mu: S["rnd"].choice((0, 2, 2, 2, 3, 0xFFFFFFFF))},
        inputs=lambda rnd, args: [rnd.choice((0, 1, 1, 2, 2, 3, 9)), b"mp_raid\0"], seeds=500),
    case("BG_GetFactionColor", more=table, calls=FACTION_CALLS, fakes=FACTION_FAKES, seeds=500,
         inputs=lambda rnd, args: [b"seals\0", ("q", OBJECTS + 0x100)]),
    case("BG_GetFieldOffset", more=fields, keep=("I_stricmp",), observe={"Com_Error": "iss"}, fakes=RETURNS, inputs=lambda rnd, args: [
        ("q", OBJECTS + 0x100), rnd.randrange(-1, 9), rnd.choice((b"HEALTH\0", b"worldfields[0]\0", b"y\0", b"X\0"))]),
]
