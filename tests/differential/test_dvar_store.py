"""universal/dvar.cpp and qcommon/dvar_cmds.cpp, Store build: the dvars' values, registrations and setters, their lock,
and the dvar console commands.

A dvar is 0x68 bytes: name 0, hash 10, flags 14, type 18, current 20, latched 30, reset 40, domain 50, next 60. Values
and domains are passed by address of a copy on the caller's stack: the bytes that their type uses are what is compared,
the rest is what the stack held (in the original too).
"""
import random
import re
import struct

from harness import OBJECTS, STACK, STACK_SIZE, TLS_BLOCK
from store_globals import at
from unicorn import x86_const as X

BASE = OBJECTS + 0x100000
DVAR, OUT, NAMES, STRINGS, RECORDS, ARGS, POINTERS = (BASE + 0x2000 * i for i in range(1, 8))
CRIT, COUNT, SORTED, POOL_ = at(0x14413FEE0), at(0x142161680), at(0x144129C3F), at(0x144147EF0)
LANES = {2: 1, 3: 2, 4: 3, 5: 4, 11: 3, 12: 3}
SIZE = {1: 1, 2: 4, 3: 8, 4: 12, 5: 16, 6: 4, 7: 4, 8: 8, 9: 4, 10: 8, 11: 12, 12: 12}
ARG = (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8, X.UC_X86_REG_R9)
state = {}


def argument(mu, i):
    if i < 4:
        return mu.reg_read(ARG[i])
    return struct.unpack("<Q", mu.mem_read(mu.reg_read(X.UC_X86_REG_RSP) + 8 + 8 * i, 8))[0]


def text(mu, address):
    out = b""
    while address and (c := bytes(mu.mem_read(address, 1))) != b"\0" and len(out) < 0x400:
        out += c
        address += 1
    return out if address else b"<null>"


def record(*parts):
    data = b"|".join(p if isinstance(p, bytes) else struct.pack("<Q", p & 0xFFFFFFFFFFFFFFFF) for p in parts)
    state["m"].program_write(RECORDS + 0x100 * state["n"], (data + b"\0" * 0x100)[:0x100])
    state["n"] += 1


def formatted(mu, first):
    """The format string that is argument `first`, and what its conversions are given."""
    fmt, out = text(mu, argument(mu, first)), []
    for i, kind in enumerate(re.findall(rb"%(?:ll)?([a-z])", fmt)):
        value = argument(mu, first + 1 + i)
        out.append(text(mu, value) if kind == b"s" else struct.pack("<Q", value) if kind == b"g" or b"%ll" in fmt
                   else struct.pack("<I", value & 0xFFFFFFFF))
    return fmt + b"(" + b",".join(out) + b")"


def va(mu):
    got = formatted(mu, 0)
    record(b"va", got)
    return NAMES + 0x1000 + 0x40 * (state["n"] % 8)


def sprintf(mu):
    got = formatted(mu, 2)
    record(b"sprintf", argument(mu, 1) & 0xFFFFFFFF, got)
    state["m"].program_write(argument(mu, 0), b"text %d" % state["n"] + b"\0")
    return 6


def printf(mu):
    record(b"FS_Printf", argument(mu, 0) & 0xFFFFFFFF, formatted(mu, 1))


def value(mu, address, kind, strings=True):
    data = bytes(mu.mem_read(address, SIZE.get(kind, 16)))
    if kind == 8 and strings and STACK <= struct.unpack("<Q", data)[0] < STACK + STACK_SIZE:
        return text(mu, struct.unpack("<Q", data)[0])  # a string made on the caller's stack
    return data


def set_variant(mu):
    dvar = argument(mu, 0)
    kind = struct.unpack("<I", mu.mem_read(dvar + 0x18, 4))[0]
    kind = kind if kind in state["numbers"] else 8
    record(b"set", dvar, value(mu, argument(mu, 1), kind), argument(mu, 2) & 0xFFFFFFFF)
    if state.get("shrink") and state["n"] == state["shrink"]:  # a callee may change how many dvars there are
        state["m"].program_write(COUNT, struct.pack("<I", 2))


def domain(mu, address, kind):
    data = bytes(mu.mem_read(address, 16))
    return data if kind in (1, 8) else data[:8] if kind == 6 else data[:4] + data[8:]


def register_new(mu):
    kind = argument(mu, 1) & 0xFFFFFFFF
    record(b"new", argument(mu, 0), kind, argument(mu, 2) & 0xFFFFFFFF, value(mu, argument(mu, 3), kind),
           domain(mu, argument(mu, 4), kind), text(mu, argument(mu, 5)))
    return DVAR + 0x500


def reregister(mu):
    kind = argument(mu, 2) & 0xFFFFFFFF
    record(b"again", argument(mu, 0), argument(mu, 1), kind, argument(mu, 3) & 0xFFFFFFFF, value(mu, argument(mu, 4), kind),
           domain(mu, argument(mu, 5), kind), text(mu, argument(mu, 6)))


def begin(w, rnd, numbers=()):
    state.clear()
    state.update(m=w.m, n=0, rnd=random.Random(rnd.random()), numbers=numbers)
    for i in range(8):
        w.write(STRINGS + 0x100 * i, b"text%d\0" % (i // 2))  # equal text at different addresses too
        w.write(NAMES + 0x100 * i, (b"r_One\0", b"R_two\0", b"r_one\0", b"\0", b"cl_CDkey\0", b"sv_\xe9\xc9\0", b"cl_cdkeys\0",
                                    b"cl_cdke\0")[i])


special = (0.0, -0.0, 1.0, 0.5, 0.25, -3.5, 1.5, float("nan"), 1e-9, 255.0)


def bits(rnd, kind):
    """16 bytes of a value: the type's, and rubbish after them."""
    lanes = LANES.get(kind)
    data = struct.pack(f"<{lanes}f", *(rnd.choice(special) for _ in range(lanes))) if lanes else \
        struct.pack("<Q", STRINGS + 0x100 * rnd.randrange(8)) if kind == 8 else \
        struct.pack("<I", rnd.randrange(3)) if kind == 7 else rnd.randbytes(8) if rnd.random() < 0.6 else b"\1" * 8
    return (data + rnd.randbytes(16))[:16]


def dvar(w, rnd, address=DVAR, kind=None, name=None, flags=None):
    kind = rnd.randrange(14) if kind is None else kind
    slots = [bits(rnd, kind) for _ in range(3)]
    for i in range(1, 3):
        if rnd.random() < 0.3:
            slots[i] = slots[0]
    if kind == 8:
        slots = [struct.pack("<QQ", 0, 0) if rnd.random() < 0.2 else s for s in slots]
    limits = struct.pack("<QQ", rnd.choice((0, 3)), POINTERS) if kind == 7 else rnd.randbytes(16)
    w.write(POINTERS, struct.pack("<4Q", *(STRINGS + 0x100 * i for i in range(3)), 0))
    w.write(address, struct.pack("<QQIIIB3x", (NAMES + 0x100 * rnd.randrange(8) if rnd.random() < 0.9 else 0) if name is None
                                 else name, NAMES, rnd.getrandbits(32), rnd.getrandbits(32) if flags is None else flags, kind, 0)
            + b"".join(slots) + limits + bytes(8))
    return kind


def one(name, count, setup, args, ret="void", fakes=None, observe=None, imports=None):
    """A case of `count` made-up inputs; args(rnd) gives the arguments."""
    from store_globals import store_build

    def make(i):
        seed = f"{name} {i}"
        return {"args": args(random.Random(seed + " args")), "setup": lambda w: setup(w, random.Random(seed))}
    return {"name": name, "ret": ret, "builds": [store_build()], "inputs": [make(i) for i in range(count)],
            "fakes": fakes or {}, "observe": observe or {}, "imports": imports or {}}


def equal_inputs():
    case = one("Dvar_ValuesEqual", 700, None, lambda rnd: [], "int")
    for i, inp in enumerate(case["inputs"]):
        kind = i % 14
        rnd = random.Random(f"equal {i}")
        a, b = bits(rnd, kind), bits(rnd, kind)
        if rnd.random() < 0.7:
            other, b = b, bytearray(a)
            if kind == 8:
                b[1] ^= rnd.randrange(8)  # the same string, one with the same text, or another
            elif rnd.random() < 0.7:
                lane = 4 * rnd.randrange(max(1, LANES.get(kind, 2)) + 1) % 16
                b[lane:lane + 4] = other[:4]
        inp["args"] = [kind, ("q", OUT), ("q", OUT + 0x40)]

        def setup(w, a=a, b=bytes(b), rnd=rnd):
            begin(w, rnd)
            w.write(OUT, a)
            w.write(OUT + 0x40, b)
        inp["setup"] = setup
    return case


def value_setup(w, rnd, kind=None):
    begin(w, rnd)
    kind = dvar(w, rnd, kind=kind)
    w.write(OUT, bits(rnd, kind))
    w.u64(at(0x142275610), STRINGS - 0x1000)


def string_dvar(w, rnd):
    value_setup(w, rnd, 8)


def intern(mu):
    record(b"intern", text(mu, argument(mu, 0)), argument(mu, 1) & 0xFFFFFFFF, argument(mu, 2) & 0xFFFFFFFF)
    return state["rnd"].choice((0, 1, 77, 0x10000))


def setter(numbers):
    def run(w, rnd):
        begin(w, rnd, numbers)
        dvar(w, rnd, kind=rnd.choice(numbers) if rnd.random() < 0.6 else None)
    return run


def dvar_or_null(rnd):
    return ("q", DVAR if rnd.random() < 0.9 else 0)


number = lambda rnd: ("f", rnd.choice((0.0, 1.0, -2.5, 1e9, 0.1)))
integer = lambda rnd: rnd.choice((0, 1, 5, -7, 0x7FFFFFFF, rnd.getrandbits(32)))
SET = {"Dvar_SetVariant": set_variant, "Com_sprintf": sprintf}
FIND_NAME = "?Dvar_FindMalleableVar@@YAPEAUdvar_t@@PEBD@Z"
SORT = "??$_Sort_unchecked@PEAPEAUdvar_t@@_JP6A_NPEBU1@0@Z@std@@YAXPEAPEAUdvar_t@@0_JP6A_NPEBU1@2@Z@Z"
FIND_HASH = "?Dvar_FindMalleableVar@@YAPEAUdvar_t@@J@Z"
REGISTER = {FIND_NAME: lambda mu: DVAR if state["rnd"].random() < 0.5 else 0, "Dvar_RegisterNew": register_new,
            "Dvar_Reregister": reregister}
name = lambda rnd: ("q", NAMES + 0x100 * rnd.randrange(8))
register = lambda n, args: one(n, 24, begin, lambda rnd: [name(rnd), *(a(rnd) for a in args)], "uint64", REGISTER,
                               {FIND_NAME: "q"})


def lock(w, rnd):
    """Another reader or writer holds the lock for a while: each Sleep may let one go (or, the first time, take it)."""
    begin(w, rnd)
    state["others"] = [rnd.choice((0, 0, 1, 2)), rnd.choice((0, 0, 0, 1))]
    w.write(CRIT, struct.pack("<ii", *state["others"]))


def sleep(m, mu):
    record(b"sleep", mu.reg_read(X.UC_X86_REG_RCX) & 0xFFFFFFFF, bytes(mu.mem_read(CRIT, 8)))
    readers, writers = struct.unpack("<ii", mu.mem_read(CRIT, 8))
    others = state["others"]
    i = 0 if others[0] else 1
    if others[i]:
        others[i] -= 1
        counts = [readers, writers]
        counts[i] -= 1
        m.program_write(CRIT, struct.pack("<ii", *counts))


SLEEP = {"kernel32.dll!Sleep": (sleep, 1)}


def held(what):
    """The callee sees the lock taken."""
    def run(mu):
        record(what, bytes(mu.mem_read(CRIT, 8)), argument(mu, 0), argument(mu, 1), argument(mu, 2))
    return run


def sorting(w, rnd):
    lock(w, rnd)
    w.write(SORTED, bytes([rnd.randrange(2)]))
    w.u32(COUNT, rnd.choice((0, 1, 9)))


def cheats(w, rnd):
    lock(w, rnd)
    count = rnd.choice((0, 1, 5))
    w.u32(COUNT, count)
    for i in range(6):
        dvar(w, rnd, POOL_ + 0x68 * i, flags=rnd.choice((0x80, 0xFFFFFFFF, 0x80, 0, 0xFFFFFF7F)))
    state["numbers"] = tuple(k for k in range(16) if k != 8)
    state["shrink"] = rnd.choice((0, 0, 1))


def find(w, rnd):
    lock(w, rnd)
    for i in range(4):
        w.write(DVAR + 0x100 * i, bytes(0x10) + struct.pack("<I", HASHES[i]) + bytes(0x4C) +
                struct.pack("<Q", DVAR + 0x100 * (i + 1) if i < 3 else 0))
    w.u64(at(0x1441B04F0) + 8 * 0x155, DVAR)


HASHES = (0x155, 0x80000155, 0xFFFFFD55, 0x7ABCD155)


def commands(w, rnd, arguments=(0, 1, 2, 3)):
    """What a console command finds: its arguments (this thread's CmdArgs) and the sorted dvars."""
    begin(w, rnd)
    argc, nesting = rnd.choice(arguments), rnd.randrange(3)
    w.u64(TLS_BLOCK + 0xB0, BASE)
    w.u64(BASE + 0x20, ARGS)
    w.u32(ARGS, nesting)
    w.write(ARGS + 0xA8, struct.pack("<8i", *(argc if i == nesting else 7 for i in range(8))))
    w.write(ARGS + 0xC8, struct.pack("<8Q", *(ARGS + 0x200 if i == nesting else 0 for i in range(8))))
    w.write(ARGS + 0x200, struct.pack("<3Q", STRINGS, 0 if rnd.random() < 0.1 else NAMES + 0x100 * rnd.randrange(8), STRINGS))
    w.write(SORTED, b"\1")
    count = rnd.randrange(4)
    w.u32(COUNT, count)
    kinds = [rnd.choice((1, 2, 6, 6, 7, 9)) for _ in range(4)]
    for i in range(4):
        dvar(w, rnd, DVAR + 0x100 * i, kind=kinds[i], name=NAMES + 0x100 * rnd.randrange(8))
    w.write(at(0x14413FEF0), struct.pack("<4Q", *(DVAR + 0x100 * i for i in range(4))))
    w.u32(at(0x14449E974), rnd.randrange(2))
    w.u32(at(0x1421E448C), 7777)


def time_get_time(m, mu):
    record(b"time")
    mu.reg_write(X.UC_X86_REG_RAX, 9000 + 3 * state["n"])


def to_string(mu):
    dvar_ = argument(mu, 0)
    kind = struct.unpack("<I", mu.mem_read(dvar_ + 0x18, 4))[0]
    record(b"ValueToString", dvar_, value(mu, argument(mu, 1), kind))
    return STRINGS + 0x100 * state["rnd"].randrange(8)


def int_text(mu):
    """va, after which the command may have other arguments (its count is read again)."""
    out = va(mu)
    if state["rnd"].random() < 0.2:
        state["m"].program_write(ARGS + 0xA8, struct.pack("<8i", *[1] * 8))
    return out


def tolower(m, mu):
    c = mu.reg_read(X.UC_X86_REG_RCX) & 0xFFFFFFFF
    record(b"tolower", c)
    mu.reg_write(X.UC_X86_REG_RAX, c + 32 if 65 <= c <= 90 else c)


def called(what, *kinds, result=None):
    def run(mu):
        record(what, *(text(mu, argument(mu, i)) if k == "s" else argument(mu, i) & (0xFFFFFFFF if k == "i" else -1)
                       for i, k in enumerate(kinds)))
        return result(mu) if result else None
    return run


some = lambda *choices: lambda mu: state["rnd"].choice(choices)
COMMAND = {"Dvar_ValueToString": to_string, "Com_Filter": called(b"filter", *"ss", result=some(0, 1, 1)),
           "Com_sprintf": sprintf, "FS_Printf": printf, "va": va, "Dvar_Sort": called(b"sort"),
           "Dvar_IsValidName": called(b"valid", "s", result=some(0, 1, 1, 1)),
           "Dvar_ToggleInternal": called(b"toggle", result=some(0, 1, 1)),
           FIND_NAME: called(b"find", "s", result=some(0, DVAR, DVAR + 0x100)),
           "Dvar_SetFromStringFromSource": called(b"from string", *"qqi"),
           "_Dvar_RegisterString": called(b"register", *"sqi"),
           "Dvar_ValuesEqual": lambda mu: (record(b"equal", argument(mu, 0) & 0xFFFFFFFF,
                                                  bytes(mu.mem_read(argument(mu, 1), 4)), bytes(mu.mem_read(argument(mu, 2), 4))),
                                           state["rnd"].randrange(2))[1]}
nothing = lambda rnd: []


def dump(w, rnd):
    commands(w, rnd)
    w.write(OUT, struct.pack("<iiQ", 5, 0, rnd.choice((0, STRINGS, NAMES))))


def command(name, args=nothing, setup=commands, seeds=60, **more):
    return one(name, seeds, setup, args, fakes=dict(COMMAND, **more), imports={"winmm.dll!timeGetTime": (time_get_time, 0)})


def color_setup(w, rnd):
    begin(w, rnd)
    w.write(OUT, b"\x55" * 8)


def scan(mu):
    """sscanf fills the first components, as many as there are."""
    record(b"sscanf", text(mu, argument(mu, 0)), text(mu, argument(mu, 1)))
    rnd = state["rnd"]
    count = rnd.choice((0, 1, 3, 4, 4, 4, 4))
    for i in range(count):
        x = rnd.choice((0.0, -0.0, 1.0, 0.5, 0.999, 1.7, -2.0, float("nan"), float("inf"), rnd.random(), rnd.random()))
        state["m"].program_write(argument(mu, 2 + i), struct.pack("<f", x))
    return count


CASES = [
    one("Dvar_CompareNames", 64, lambda w, rnd: (begin(w, rnd), dvar(w, rnd), dvar(w, rnd, DVAR + 0x100)),
        lambda rnd: [("q", DVAR), ("q", DVAR + 0x100)], "bool", {"I_stricmp": some(-5, -1, 0, 1, 0x7FFFFFFF)},
        {"I_stricmp": "qq"}),
    one("Dvar_Sort", 80, sorting, nothing, fakes={SORT: held(b"sort")}, observe={SORT: "qqqq"}, imports=SLEEP),
    one("Dvar_AssignCurrentStringValue", 200, string_dvar, lambda rnd: [("q", DVAR), ("q", OUT + 0x40),
        ("q", STRINGS + 0x100 * rnd.randrange(8))], fakes={"SL_GetStringOfSize": intern}),
    one("Dvar_AssignResetStringValue", 200, string_dvar, lambda rnd: [("q", DVAR), ("q", OUT + 0x40),
        ("q", STRINGS + 0x100 * rnd.randrange(8))], fakes={"SL_GetStringOfSize": intern}),
    one("Dvar_ValueToString", 300, value_setup, lambda rnd: [("q", DVAR), ("q", OUT)], "cstr", {"va": va}),
    one("Dvar_StringToColor", 400, color_setup, lambda rnd: [("q", STRINGS), ("q", OUT)], fakes={"sscanf": scan}),
    equal_inputs(),
    one("Dvar_SetLatchedValue", 600, value_setup, lambda rnd: [("q", DVAR), ("q", OUT)],
        fakes={"SL_GetStringOfSize": intern, "FreeString": lambda mu: record(b"free", argument(mu, 0), bytes(mu.mem_read(DVAR + 0x30, 8)))}),
    one(FIND_HASH, 80, find, lambda rnd: [rnd.choice(HASHES + (0x555, 0x155 ^ 0x400, 0))], "uint64", imports=SLEEP),
    one(FIND_NAME, 40, begin, lambda rnd: [name(rnd) if rnd.random() < 0.9 else 0], "uint64",
        {FIND_HASH: lambda mu: DVAR}, {FIND_HASH: "i"},
        {"api-ms-win-crt-string-l1-1-0.dll!tolower": (tolower, 1)}),
    register("_Dvar_RegisterBool", (lambda rnd: rnd.choice((0, 1)), integer, name)),
    register("_Dvar_RegisterInt", (integer, integer, integer, integer, name)),
    register("_Dvar_RegisterString", (name, integer)),
    one("_Dvar_RegisterEnum", 24, lambda w, rnd: (begin(w, rnd), w.write(POINTERS, struct.pack("<4Q", *([STRINGS] * 3), 0))),
        lambda rnd: [name(rnd), ("q", POINTERS + 8 * rnd.randrange(4)), integer(rnd), integer(rnd)], "uint64", REGISTER, {FIND_NAME: "q"}),
    one("Dvar_SetIntFromSource", 100, setter((6, 7)), lambda rnd: [dvar_or_null(rnd), integer(rnd), rnd.randrange(4)], fakes=SET),
    one("Dvar_SetFloatFromSource", 100, setter((2,)), lambda rnd: [dvar_or_null(rnd), number(rnd), rnd.randrange(4)], fakes=SET),
    one("Dvar_SetVec4", 100, setter((5,)), lambda rnd: [dvar_or_null(rnd), *(number(rnd) for _ in range(4))], fakes=SET),
    one("Dvar_SetCheatState", 80, cheats, nothing, fakes=SET, imports=SLEEP),
    command("Dvar_TogglePrint_f"), command("Dvar_SetToTime_f", seeds=200, va=int_text),
    command("Dvar_WriteSingleVariable", lambda rnd: [dvar_or_null(rnd), ("q", ARGS + 0xA8)], seeds=200),
    # without a dvar (1403A8D2C) the original goes on to read its value, and crashes
    command("Dvar_WriteSingleDefault", lambda rnd: [("q", DVAR), ("q", ARGS + 0xA8)], seeds=200),
    command("Dvar_ListSingle", lambda rnd: [dvar_or_null(rnd), ("q", rnd.choice((0, STRINGS)))]),
    command("Dvar_List_f", Dvar_ListSingle=called(b"list", *"qq")),
    command("Com_DvarDumpSingle", lambda rnd: [dvar_or_null(rnd), ("q", OUT)], dump, 120),
    command("Dvar_Dump_f", Com_DvarDumpSingle=lambda mu: (record(b"dump", argument(mu, 0), bytes(mu.mem_read(argument(mu, 1), 16))),
        state["m"].program_write(argument(mu, 1), struct.pack("<I", 40 + state["n"])))[0]),
]
