"""universal/com_expressions_eval.cpp, Store build: the evaluator, its operand stack and the menu expressions' functions.

An operand is 16 bytes: its type at 0 and its value at 8; a list has up to 10 of them and their count at A0; the stack
has 60 lists of A8 bytes and their count at 2760. Each function runs on a stack of made-up lists, the top one mostly as
long as it expects. The whole stack is compared, padding included: both the original and the reconstruction store whole
operands, whose unset bytes are the harness's stack fill. Types other than int, float and string (an address, a dvar)
are given only where a function has something for them: no name, or whatever the next temporary buffer held.
"""
import random
import struct

import test_dvar_store as dvars
from harness import OBJECTS, STACK, STACK_SIZE
from store_globals import at, store_build
from test_dvar_store import NAMES, STRINGS, argument, called, record, some, state, text
from unicorn import x86_const as X

EVAL = OBJECTS + 0x120000
CG = OBJECTS + 0x140000
OUT = EVAL + 0x4000
RPN = OUT + 0x100
TABLE = OUT + 0x800
WORDS = (b"12", b"", b"0", b"-3", b"4", b"1.5", b"18446744073709551615", b"text", b"100000000000", b"63", b"2")
INTS = (0, 1, 2, 3, 4, 5, 8, 9, -1, 63, 64, 255, 256, 7, 31)
FLOATS = (0.0, 1.0, 2.7, -1.5, 3.99, 0.25, 100.0, -0.0, 4.0)


def operand(rnd, kind=None):
    kind = rnd.choice((0, 0, 1, 2)) if kind is None else kind
    data = struct.pack("<i", rnd.choice(INTS)) + rnd.randbytes(4) if kind == 0 else \
        struct.pack("<f", rnd.choice(FLOATS)) + rnd.randbytes(4) if kind == 1 else \
        struct.pack("<Q", OUT + 0x1000 + 0x40 * rnd.randrange(len(WORDS))) if kind == 2 else rnd.randbytes(8)
    return struct.pack("<I", kind) + rnd.randbytes(4) + data


def stack(count, kinds=(), more=None):
    """A stack whose top list has `count` operands, or any of several counts, of the kinds given for each."""
    def run(w, rnd):
        dvars.begin(w, rnd)
        state["m"] = w.m
        for i, word in enumerate(WORDS):
            w.write(OUT + 0x1000 + 0x40 * i, word + b"\0")
        for i in range(4):
            mapped = rnd.random() < 0.8
            w.write(at(0x141EF91E0) + 24 * i + 4, struct.pack("<ii", i if mapped else 9, rnd.randrange(4)))
        lists = rnd.choice((1, 1, 2, 3, 4)) if rnd.random() < 0.95 else rnd.choice((0, -1))
        for n in range(5):
            size = rnd.choice(count) if isinstance(count, tuple) else count
            if rnd.random() < 0.12:
                size = rnd.randrange(5)
            data = b"".join(operand(rnd, rnd.choice(kinds[i]) if i < len(kinds) and rnd.random() < 0.95 else None)
                            for i in range(10))
            w.write(EVAL + 0xA8 * n, data + struct.pack("<i", size) + rnd.randbytes(4))
        w.write(EVAL + 0x2760, struct.pack("<i", lists))
        if lists < 1:  # the operand such a stack gives is 0: only some originals copy the unset bytes around it
            w.write(EVAL + 4, b"\xCC" * 4)
            w.write(EVAL + 12, b"\xCC" * 4)
        if more:
            more(w, rnd)
    return run


def error(name):
    def run(mu):
        got = dvars.formatted(mu, 0)
        record(name, got)
    return run


def va(mu):
    if text(mu, argument(mu, 0)) == b"%*.*f":
        record(b"va %*.*f", argument(mu, 1) & 0xFFFFFFFF, argument(mu, 2) & 0xFFFFFFFF, argument(mu, 3))
        return NAMES
    return dvars.va(mu)


def atof(m, mu):
    word = text(mu, mu.reg_read(X.UC_X86_REG_RCX))
    value = {b"-3": -3.0, b"1.5": 1.5, b"100000000000": 1e11, b"18446744073709551615": 1.8446744073709552e19}.get(
        word, float(word) if word.isdigit() else 0.0)
    mu.reg_write(X.UC_X86_REG_XMM0, struct.unpack("<Q", struct.pack("<d", value))[0])


def atoi64(m, mu):
    word = text(mu, mu.reg_read(X.UC_X86_REG_RCX))
    value = min(int(word), (1 << 63) - 1) if word.lstrip(b"-").isdigit() else 0
    mu.reg_write(X.UC_X86_REG_RAX, value & 0xFFFFFFFFFFFFFFFF)


CONVERT = "api-ms-win-crt-convert-l1-1-0.dll!"
IMPORTS = {CONVERT + "atof": (atof, 1), CONVERT + "_atoi64": (atoi64, 1)}


def conversions(whole):
    """The arguments up to their count, and past them (`whole`), where the caller cleared them."""
    def run(mu):
        count, *strings = struct.unpack("<i4x9Q", mu.mem_read(argument(mu, 1), 0x50))
        record(b"conversions", text(mu, argument(mu, 0)), count, *(text(mu, s) for s in strings[:count]),
               *(strings[count:] if whole else ()))
        size = argument(mu, 3) & 0xFFFFFFFF
        record(b"size", size)
        out = state["rnd"].choice((b"", b"a message", b"y" * (size - 1)))
        state["m"].program_write(argument(mu, 2), out + b"\0")
    return run


FAKES = {"Expression_Error": error(b"error"), "Expression_Warn": error(b"warning"), "va": va, "Com_sprintf": dvars.sprintf,
         "UI_SafeTranslateString": called(b"translate", "s", result=lambda mu: NAMES + 0x100),
         "UI_ReplaceConversions": conversions(True)}
NUMBER = (0, 0, 1, 2)
TEXT = (0, 1, 2, 2, 3)


def expression(name, count, kinds=(), more=None, seeds=150, **fakes):
    """An expression function on a made-up stack: what it leaves on it and what it calls."""
    imports = dict(IMPORTS)
    return dvars.one(name, seeds, stack(count, kinds, more), lambda rnd: [rnd.randrange(4), ("q", 0), ("q", EVAL)],
                     fakes=dict(FAKES, **fakes), imports=imports)


answer = some(-1, 0, 1, 3, 77, 63, 255, 12)
yes_no = some(0, 1)
string = some(0, NAMES, NAMES + 0x300, STRINGS)
long_text = lambda mu: state["rnd"].choice((0, NAMES, NAMES + 0x300, OUT + 0x1400))


def long_string(w, rnd):
    w.write(OUT + 0x1400, b"z" * rnd.choice((254, 255, 256, 300)) + b"\0")
    w.u32(at(0x144129C6C), rnd.choice((0, 5, 30, 31, 31, 0xFFFFFFFB)))  # it is never negative, but has code for it


def options(w, rnd):
    w.write(at(0x1443BEF48), struct.pack("<6i", *(rnd.randrange(6) for _ in range(6))))
    w.write(at(0x1443BF760), struct.pack("<600i", *(rnd.getrandbits(32) - (1 << 31) for _ in range(600))))


ITEMS = at(0x1443B2110) + 8


def items(w, rnd):
    for i in (*range(10), 31, 63, 64, 255, 12, 18):
        w.write(ITEMS + 0x98 * i, rnd.randbytes(0x98))
        w.write(ITEMS + 0x98 * i + 0xB, bytes([rnd.getrandbits(8) | (4 if rnd.random() < 0.85 else 0)]))
        w.write(ITEMS + 0x98 * i + 0x14, struct.pack("<i", rnd.choice((-1, 0, 5, 43, 44, 20, 11, 30))))
        w.write(ITEMS + 0x98 * i + 0x34, bytes([rnd.randrange(12)]))
    w.write(at(0x140D2E920) + 8 * 20, bytes(8))  # a loadout slot without a name
    w.write(at(0x144274508) - 0x200, rnd.randbytes(0xA00))


def bombs(w, rnd):
    w.u64(at(0x140E53A20), CG)
    w.write(CG + 0x6B440 - 0x40, rnd.randbytes(0x60))


def windows(w, rnd):
    for client in range(4):
        for i in range(4):
            w.write(at(0x143C256A0) + 0x2BE0 * client + 0x40 * i, struct.pack("<i", rnd.choice((0, 1, -1, 3))))


def emblems(w, rnd):
    long_string(w, rnd)
    w.u64(at(0x144391668), OUT + 0x2000 - 0x13170)
    w.write(OUT + 0x2000, struct.pack("<i", rnd.choice((0, 3, 9))) + rnd.randbytes(0x200))


def parties(w, rnd):
    for party in (0x142D72DE0, 0x142D66F70):
        w.write(at(party) + 0xA094, struct.pack("<ii", rnd.choice((0, 1, 1, 7)), rnd.choice((1, 1, 1, 0, 2))))


def host(w, rnd):
    long_string(w, rnd)
    n = rnd.randrange(19)
    w.u32(at(0x142D7CD88), n)
    w.write(at(0x142D73030) + 0x148 * n, b"the host\0")


def names(w, rnd):
    long_string(w, rnd)
    for i in range(-1, 4):
        w.write(at(0x143052692) + 0x1170 * i, b"Player %d\0" % i)


def table(w, rnd):
    w.u32(at(0x144129C6C), rnd.choice((0, 5, 30, 31, 31, 0xFFFFFFFB)))  # it is never negative, but has code for it
    columns, rows = rnd.choice((0, 2, 5)), rnd.choice((0, 3, 6))
    w.write(TABLE, struct.pack("<QiiQQ", NAMES, columns, rows, TABLE + 0x40, 0))
    w.write(TABLE + 0x40, b"".join(struct.pack("<Qq", rnd.choice((0, NAMES, STRINGS, STRINGS + 0x100)), 0) for _ in range(40)))


def get_asset(mu):
    record(b"table", text(mu, argument(mu, 0)))
    state["m"].program_write(argument(mu, 1), struct.pack("<Q", TABLE))


def find_location(mu):
    record(b"find", argument(mu, 0), text(mu, argument(mu, 1)))
    state["m"].program_write(argument(mu, 2), struct.pack("<I", state["rnd"].randrange(256)))
    return state["rnd"].randrange(2)


def comma(w, rnd):
    if rnd.random() < 0.3:
        for i in range(3):
            w.write(EVAL + 0xA8 * i + 0xA0, struct.pack("<i", rnd.choice((0, -1, 4, 5, 6, 10))))


def clock(w, rnd):
    dvars.begin(w, rnd)
    w.u32(at(0x14449E974), rnd.randrange(2))
    w.u32(at(0x1421E448C), 100)
    w.write(at(0x142155E00), struct.pack("<ii", 8903 + rnd.choice((-5001, -5000, -4999, -4990, 0, 100, -9000)), rnd.choice((0, 9, 10, 11, 12, 50))))


def reporting(w, rnd):
    dvars.begin(w, rnd)
    for i, word in enumerate(WORDS):
        w.write(OUT + 0x1000 + 0x40 * i, word + b"\0")
    w.write(OUT, struct.pack("<Qii", NAMES, 321, 4))
    w.u64(at(0x144129C78), OUT if rnd.random() < 0.7 else 0)


def snprintf(mu):
    fmt = text(mu, argument(mu, 2))
    record(b"snprintf", argument(mu, 1), dvars.formatted(mu, 2))
    prefix = b"prefix %d: " % (len(fmt) % 7)
    state["m"].program_write(argument(mu, 0), prefix + b"\0")
    return len(prefix)


def vsprintf(m, mu):
    """The message goes right after the prefix; its arguments follow the format."""
    buffer, args = argument(mu, 1), argument(mu, 5)
    record(b"vsprintf", argument(mu, 0), bytes(mu.mem_read(buffer - 11, 11)), argument(mu, 2), text(mu, argument(mu, 3)),
           bytes(mu.mem_read(args, 24)))
    mu.reg_write(X.UC_X86_REG_RAX, 3)


def report(name, always):
    def setup(w, rnd):
        reporting(w, rnd)
        if always:  # without a statement the original reads through null
            w.u64(at(0x144129C78), OUT)
    return dvars.one(name, 40, setup, lambda rnd: [("q", STRINGS + 0x100 * rnd.randrange(8)), *(("q", rnd.getrandbits(64)) for _ in range(3))],
                     fakes={"Expression_ErrorOutputLimited": some(0, 0, 0, 1), "_snprintf": snprintf},
                     imports={"api-ms-win-crt-stdio-l1-1-0.dll!__stdio_common_vsprintf": (vsprintf, 6)})


def evaluated(mu):
    record(b"evaluate", *(argument(mu, i) for i in range(3)))
    kind = state["rnd"].choice((0, 1, 2, 3, 4))
    data = operand(state["rnd"], kind)
    state["m"].program_write(argument(mu, 3), data)
    return state["rnd"].choice((0, 1, 1, 1))


def long_sprintf(mu):
    dvars.sprintf(mu)
    return state["rnd"].choice((-1, 0, 5))


def rpn(w, rnd):
    """A statement: constants, commands by number or already by address, and an entry of no known kind."""
    dvars.begin(w, rnd)
    for i, word in enumerate(WORDS):
        w.write(OUT + 0x1000 + 0x40 * i, word + b"\0")
    for i in range(400):
        w.u32(at(0x14412BC80) + 4 * i, rnd.choice((3, 4)))
    entries = []
    depth = 0
    for _ in range(rnd.choice((0, 1, 2, 3, 5, 8))):
        kind = rnd.choice((0, 0, 1, 1, 2, 4)) if depth else 0
        if kind == 0:
            depth += 1
            data = operand(rnd)
        elif kind == 1:
            data = struct.pack("<I", rnd.choice((18, 23, 24, 25, 399, 27, 7, 7))) + rnd.randbytes(12)
        elif kind == 2:
            data = struct.pack("<Q", at(rnd.choice((0x140457F10, 0x140458070, 0x140459180)))) + rnd.randbytes(8)
        else:
            data = rnd.randbytes(16)
        entries.append(struct.pack("<I", kind) + rnd.randbytes(4) + data)
    w.write(RPN, b"".join(entries) + struct.pack("<I", 3))
    w.write(OUT, struct.pack("<QiiQ", NAMES, 321, len(entries), RPN))


def command(name):
    """A function the statement calls: takes one or two lists off and leaves one, or leaves too much or nothing."""
    def run(mu):
        stack_, m, rnd = argument(mu, 2), state["m"], state["rnd"]
        lists = struct.unpack("<i", mu.mem_read(stack_ + 0x2760, 4))[0]
        top = bytes(mu.mem_read(stack_ + 0xA8 * max(lists - 1, 0), 0x20)) if lists > 0 else b""
        record(name, argument(mu, 0) & 0xFFFFFFFF, argument(mu, 1), lists, top, struct.unpack("<i", mu.mem_read(stack_ + 0xA0, 4))[0])
        left = max(0, lists - rnd.choice((0, 0, 1, 1, 1, 2)))
        m.program_write(stack_ + 0xA8 * left, operand(rnd))
        m.program_write(stack_ + 0xA8 * left + 0xA0, struct.pack("<i", rnd.choice((1, 1, 1, 2, 0))))
        m.program_write(stack_ + 0x2760, struct.pack("<i", left + rnd.choice((1, 1, 1, 1, 0))))
    return run


COMMANDS = {n: command(n.encode()) for n in ("MinValue", "MaxValue", "RPN_OP_NEGATE", "RPN_OP_COMMA")}


def seconds(w, rnd):
    dvars.begin(w, rnd)
    w.write(at(0x14449E85C), struct.pack("<i", rnd.choice((-5, 0, 1, 60, 61, 3599, 3600, 3601, 7325, 86400, 86401, 200000,
                                                             rnd.randrange(400000)))))


CASES = [
    dvars.one("Expression_ErrorOutputLimited", 150, clock, lambda rnd: [], "bool",
              imports={"winmm.dll!timeGetTime": (lambda m, mu: mu.reg_write(X.UC_X86_REG_RAX, 9003), 0)}),
    report("Expression_Error", False), report("Expression_Warn", True),
    dvars.one("GetOperandList", 60, stack((1, 2, 3)), lambda rnd: [("q", EVAL), ("q", TABLE)], "bool", FAKES),
    expression("GetMachineID", 1), expression("lbGetCache", 1),
    expression("FormatFloat", (2, 3), ((1,), (0,), (0,))),
    *(expression(n, 2, ((2,), (2,))) for n in ("Add64", "Sub64", "Mul64", "Div64")),
    expression("GetCACItemIndex", 2, ((0,), (2,)),
               BG_UnlockablesGetLocalEquippedItemInSlot=called(b"equipped", *"iis", result=answer)),
    expression("GetWeaponOptionUnlockPLevel", 1, (NUMBER,),
               BG_GetWeaponOptionUnlockPLevel=called(b"plevel", "i", result=answer)),
    expression("GetClanTagAndName", 1, (), names, LiveStats_GetClanTagFeature=called(b"feature", "i", result=answer),
               Clan_GetName=called(b"clan", "i", result=lambda mu: STRINGS),
               # its first argument, the clan tag feature, isn't read, and the original doesn't set it
               PartyUI_NameWithClan=lambda mu: (record(b"name", argument(mu, 1), argument(mu, 2)), long_text(mu))[1]),
    expression("GameMode_IsMode", 1, ((0, 0, 0, 1, 2),), lambda w, rnd: w.u32(at(0x143ED8224), rnd.getrandbits(32)), 300),
    expression("GetTheaterFilmNotSelectedMessage", 1, (), host),
    expression("GetBombTime", 1, (NUMBER,), bombs),
    expression("RandomIntRange", 2, (NUMBER, NUMBER), lambda w, rnd: w.u32(at(0x140A639A8), rnd.getrandbits(32))),
    expression("RPN_OP_NEGATE", 1, ((0, 1, 2),)),
    expression("IsClanTagFeaturePurchased", 1, (NUMBER,),
               BG_UnlockablesIsClanTagFeaturePurchased=called(b"purchased", *"ii", result=yes_no)),
    expression("IsItemDualWieldPurchased", 1, (NUMBER,),
               BG_UnlockablesIsItemDualWieldPurchased=called(b"purchased", *"ii", result=yes_no)),
    # the client isn't read, and the original doesn't set it
    expression("GetActionSlotUsable", 1, (NUMBER,), CG_ActionSlotIsUsable=lambda mu: (
        record(b"usable", argument(mu, 1) & 0xFFFFFFFF), yes_no(mu))[1]),
    expression("GetWeaponOptionGroupIndex", 2, (NUMBER, NUMBER), options, 300),
    expression("IsMenuOpen", 1, ((2, 2, 2, 1, 0, 3),), Menu_IsMenuOpenAndVisible=called(b"open", *"is", result=yes_no)),
    expression("GetNumItemAttachmentsWithAttachPoint", 2, (NUMBER, NUMBER), items, 300),
    expression("GetItemAttachment", 2, (NUMBER, NUMBER), items, 300),
    expression("IsItemEquipped", 2, ((0,), (0,)), items, 400,
               BG_UnlockablesGetLocalEquippedItemInSlot=called(b"equipped", *"iis", result=some(-1, 0, 1, 2, 3, 4, 5, 8, 9))),
    expression("GetGameMessageWindowActive", 1, (NUMBER,), windows),
    expression("GetClassBonus", 1, (TEXT,), long_string, StringTable_GetAsset=get_asset,
               GetClassBonusInternal=called(b"bonus", *"iqs", result=answer)),
    expression("MinValue", (1, 2, 3, 4, 10), seeds=300), expression("MaxValue", (1, 2, 3, 4, 10), seeds=300),
    expression("ApproxEquals", 3, seeds=300),
    expression("GetDemoSegmentInformation", 2, (NUMBER, TEXT), long_string,
               Demo_GetSegmentInformation=called(b"segment", *"is", result=string)),
    # GetKeyBinding, IsMenuOpen and GetLocalVar have a name for a string here too, for a type that isn't one: 1404475D9,
    # 140447D6C and 14043E5A7 are never reached
    expression("GetKeyBinding", 1, ((2, 2, 2, 1, 0, 3),),
               UI_GetKeyBindingLocalizedString=called(b"binding", *"isqi", result=answer)),
    expression("RPN_OP_COMMA", (1, 2, 3, 5), more=comma, seeds=300),
    expression("EmblemIconUnlockDesc", 1, (NUMBER,), long_string,
               BG_EmblemsGetIconUnlockDesc=lambda mu: (record(b"icon", argument(mu, 0) & 0xFFFFFFFF, argument(mu, 1) & 0xFFFF), long_text(mu))[1]),
    expression("EmblemBackgroundUnlockDesc", 1, (NUMBER,), emblems, 300,
               BG_EmblemsGetBackgroundUnlockDesc=lambda mu: (record(b"background", argument(mu, 0) & 0xFFFFFFFF, argument(mu, 1) & 0xFFFF), long_text(mu))[1]),
    expression("GetTotalPlayersOnlineString", 1,
               LiveGroups_GetCount=called(b"count", "s", result=some(0, 7, 999, 1000, 1234567, 0xFFFFFFFF, 100000, 42))),
    expression("ToUpper", 1, (TEXT,), long_string, UI_ToUpper=called(b"upper", "s", result=string)),
    expression("CanSwitchToLobby", 2, (NUMBER, NUMBER), parties, 400,
               PartyClient_GetLargestSplitscreenMemberCount=called(b"local", "q", result=some(0, 1, 2, 4)),
               PartyClient_CountMembers=called(b"members", "q", result=some(0, 1, 2, 5, 18))),
    expression("IsItemAttachmentRecentlyUnlocked", 2, (NUMBER, NUMBER), items, 400),
    expression("TableLookupGetColumnValueForRow", 3, (TEXT, NUMBER, NUMBER), table, 500, StringTable_GetAsset=get_asset),
    expression("GetDefaultClassSlot", 2, (TEXT, TEXT), long_string,
               BG_UnlockablesGetDefaultClassSlotIndexFromName=called(b"slot", *"ss", result=answer)),
    dvars.one("GetLocalVar", 60, lambda w, rnd: (stack(1)(w, rnd), w.write(OUT, operand(rnd, rnd.choice((0, 1, 2, 2, 2, 3, 4))))),
              lambda rnd: [0, ("q", OUT)], "uint64", dict(FAKES, UILocalVar_FindLocation=find_location)),
    dvars.one("GetLocalizedTimeRemaining", 100, seconds, lambda rnd: [], "uint64",
              dict(FAKES, UI_ReplaceConversions=conversions(False))),
    dvars.one("EvaluateExpression", 600, rpn, lambda rnd: [rnd.randrange(4), ("q", 0x1234), ("q", OUT), ("q", OUT + 0x60)], "bool",
              dict(FAKES, **COMMANDS)),
    dvars.one("GetExpressionResultString", 100, stack(1), lambda rnd: [rnd.randrange(4), ("q", 0x1234), ("q", OUT)], "cstr",
              dict(FAKES, EvaluateExpression=evaluated, Com_sprintf=long_sprintf)),
]

for _case in CASES:  # some of the globals above are only identified in Store MP
    _case["builds"] = ["t6mp_msstore"]
