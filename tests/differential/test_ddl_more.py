"""ddl/ddl_api.cpp, ddl_lookup.cpp and ddl_buffer.cpp, Store build: the readers and writers test_ddl_api_store.py leaves
out, and names looked up in a definition made here (DEFINITION: a structure of members, some sharing a hash, and an enum)."""
import random
import struct

from unicorn import x86_const as X

import test_bg_unlockables as U
import test_dvar_store as dvars
from harness import OBJECTS
from store_globals import at as store_address, store_build
from test_ddl_api_store import fixed as fixed_value
from test_ddl_api_store import BUFFER, MEMBER, READ, STATE, TEXT, WRITE, buffer, offset, state
from test_dvar_store import called, one, some

MP = store_build() == "t6mp_msstore"  # what is tested here is identified in Multiplayer only so far


def at(address):
    return store_address(address) if MP else 0


STRING_INDEX = at(0x14449E9C8)
DEFINITION, STRUCTS, ENUMS, MEMBERS, HASHES, NAMES, ENUM_NAMES = (OBJECTS + 0x140000 + o for o in (0, 0x100, 0x200, 0x400, 0x1000, 0x1800, 0x2000))
FROM, TO = OBJECTS + 0x143000, OBJECTS + 0x143100


def fixed(w, rnd):
    state(missing=False)(w, rnd)
    w.write(MEMBER + 0x18, struct.pack("<I", rnd.choice((0, 1, 4, 8, 16, 30, 31, 33))))


def strings(w, rnd):
    state(sizes=(0, 7, 8, 40, 64, 512, 520, 800))(w, rnd)
    w.write(TEXT, rnd.choice((b"", b"ab", b"abcde", b"abcdefgh", b"x" * 70)) + b"\0")
    w.write(STRING_INDEX, struct.pack("<i", rnd.choice((0, 1, 62, 63, 64, 65, -1, -65))))


def whole(w, rnd):
    """A state inside BUFFER whose bits are cleared"""
    state(sizes=(1, 3, 8, 13, 16, 32, 100, 0, -8), missing=False)(w, rnd)
    w.write(STATE, struct.pack("<ii", rnd.choice((0, 1, 5, 8, 13, 16, 100)), rnd.choice((-1, 0, 2))))


def hashed(text):
    h = 0x1505
    for c in text.lower():
        h = 33 * h + c & 0xFFFFFFFF
    return h - (h >> 31 << 32)


WORDS = (b"rankxp", b"plevel", b"kills", b"deaths", b"aB", b"bA!", b"wins", b"score", b"losses")


def hash_table(names, rnd, clash):
    """(hash, index) sorted; `clash` of them are given another's hash"""
    rows = [[hashed(n), i] for i, n in enumerate(names)]
    for _ in range(clash):
        rows[rnd.randrange(len(rows))][0] = rows[rnd.randrange(len(rows))][0]
    return b"".join(struct.pack("<ii", *r) for r in sorted(rows))


def definition(w, rnd):
    dvars.begin(w, rnd)
    clash = rnd.choice((0, 2, 5))
    for i, n in enumerate(WORDS):
        w.write(NAMES + 0x20 * i, n + b"\0")
        w.write(ENUM_NAMES + 0x20 * i, n.upper() + b"\0")
        w.write(ENUM_NAMES + 0x400 + 8 * i, struct.pack("<Q", ENUM_NAMES + 0x20 * i))
        w.write(MEMBERS + 0x30 * i, struct.pack("<QiiiiIIIiii", NAMES + 0x20 * i, 96, 100 * i, 8, 0, 0, 0, 0, 3, 0, 0))
    count = rnd.choice((0, 1, 5, 9, 9, 9))
    w.write(HASHES, hash_table(WORDS[:max(count, 1)], rnd, clash))
    w.write(HASHES + 0x100, hash_table(WORDS[:max(count, 1)], rnd, clash))
    w.write(STRUCTS, b"".join(struct.pack("<QiiQQ", NAMES, 0, count, MEMBERS, HASHES) for _ in range(3)))
    w.write(ENUMS, b"".join(struct.pack("<Qi4xQQ", NAMES, count, ENUM_NAMES + 0x400, HASHES + 0x100) for _ in range(3)))
    w.write(DEFINITION, struct.pack("<iiQi4xQi4xQ", 1, 1000, STRUCTS, 3, ENUMS, 3, 0))
    w.write(MEMBER, struct.pack("<QiiiiIIIiii", 0, 96, 7, rnd.choice((8, 8, 9, 0, 7, 10)), rnd.randrange(3), 0, 0, 0,
                                rnd.choice((1, 3, 3, 9)), rnd.choice((-1, 0, 2)), 0))
    w.write(FROM, struct.pack("<iiQQi4x", 50, rnd.choice((-1, -1, -1, 0, 2)), rnd.choice((0, MEMBER, MEMBER, MEMBER)), DEFINITION, 9))
    w.write(TO, b"\x55" * 0x20)


def name(rnd):
    w = rnd.choice(WORDS + (b"nothing", b"1", b"2", b"3", b"-1", b""))
    return (w.upper() if rnd.randrange(2) else w) + b"\0"


def step(mu):
    """DDL_Lookup_MoveTo(from, name, to)"""
    dvars.record(b"lookup", *(dvars.argument(mu, i) for i in (0,)), dvars.text(mu, dvars.argument(mu, 1)), dvars.argument(mu, 2))
    if dvars.state["rnd"].random() < 0.2:
        return 0
    dvars.state["m"].program_write(dvars.argument(mu, 2), struct.pack("<ii", dvars.state["rnd"].randrange(100), 1))
    return 1


def path(w, rnd):
    U.command((WORDS, WORDS + (b"2", b"-1"), WORDS))(w, rnd)
    state()(w, rnd)
    w.write(MEMBER + 0x28, struct.pack("<i", rnd.choice((-1, -1, 0))))


def lookup(mu):
    return dvars.state["rnd"].choice((0, MEMBERS, MEMBERS + 0x60))


ARGS = lambda rnd: [("q", STATE), offset(rnd), buffer(rnd)]
STRING = {"DDL_Buffer_ReadBits": called(b"read", *"qii", result=some(0, 65, 66, 67, 68, 0x141, 90, 91, 92)),
          "DDL_Buffer_WriteBits": called(b"write", *"qiii")}
VALUES = {**READ, "DDL_ReadFixedPointValueInternal": lambda mu: (dvars.record(b"fixed", *(dvars.argument(mu, i) for i in (0,))), 1.5)[1],
          "DDL_ReadStringValueInternal": called(b"string", *"qiq", result=some(TEXT))}
KINDS = tuple(range(8)) * 3 + (8, 9, 10, -1)
FROM_ARG = lambda rnd: ("q", rnd.choice((0,) + (FROM,) * 15))

# Branches the inputs can't reach: 14052107F and 140521172 (a place found by the search tested against the table's ends),
# 140520332 (a negative number of bits)
# one case a function: test_ddl_buffer.py, which has the server's inputs, runs these too
WRITE_BITS = one("DDL_Buffer_WriteBits", 200, state(), lambda rnd: [("q", BUFFER), rnd.randrange(-20, 900), rnd.choice((0, 1, 5, 8, 9, 31, 32)), rnd.getrandbits(32)])
CASES = [
    one("DDL_WriteInt64ValueInternal", 100, state(sizes=(64, 64, 2, 0, 66)), lambda rnd: [("q", STATE), offset(rnd), ("q", rnd.getrandbits(64)), buffer(rnd)], "int", WRITE),
    one("DDL_WriteFixedPointValueInternal", 200, fixed, lambda rnd: [("q", STATE), offset(rnd), ("f", rnd.choice((0.0, 1.0, 0.1, -2.5, 1e6, 3e9, 1e20, rnd.uniform(0, 99)))), buffer(rnd)], "int", WRITE),
    one("DDL_ReadFixedPointValueInternal", 200, fixed, ARGS, "float", READ),
    one("DDL_WriteStringValueInternal", 200, strings, lambda rnd: [("q", STATE), offset(rnd), ("q", TEXT), buffer(rnd)], "int", STRING),
    one("DDL_ReadStringValueInternal", 300, strings, ARGS, "uint64", STRING),
    # 1405200D9 and what follows: the second test of a structure or an enum, which has just been ruled out
    one("DDL_ReadValueInternal", 600, state(KINDS), lambda rnd: [("q", STATE), offset(rnd), ("q", TEXT), buffer(rnd)], "int", VALUES),
    one("DDL_SetFloat", 200, state(), lambda rnd: [("q", STATE), ("f", rnd.choice((0.0, 1.0, -2.5, 1e20))), buffer(rnd)], "int", WRITE),
    # by its decorated name: DDL_SetValue is also the one that takes text; without a member the original crashes
    one("?DDL_SetValue@@YAHPEAUddlState_t@@TddlValue_t@@PEAE@Z", 500, state(KINDS), lambda rnd: [("q", STATE), ("q", rnd.choice((TEXT, rnd.getrandbits(32), 0x3F800000))), buffer(rnd)], "int",
        dict(WRITE, DDL_WriteIntValueInternal=called(b"int", *"qiiq", result=some(0, 1)), DDL_WriteInt64ValueInternal=called(b"int64", *"qiqq", result=some(0, 1)),
             DDL_WriteFixedPointValueInternal=fixed_value, DDL_WriteStringValueInternal=called(b"string", *"qiqq", result=some(0, 1)))),
    one("DDL_SetBits", 100, whole, lambda rnd: [("q", BUFFER), rnd.randrange(40), rnd.choice((-1, 0, 1, 7, 8, 31, 32, 33, 64, 100))], "int"),
    one("DDL_ZeroState", 400, whole, lambda rnd: [("q", STATE), ("q", BUFFER)]),
    one("DDL_GetStateForCmdPath", 400, path, lambda rnd: [("q", rnd.choice((0,) + (STATE,) * 9)), rnd.randrange(3), rnd.randrange(5)], "int", {"DDL_Lookup_MoveTo": step}),
    one("DDL_MoveTo", 100, definition, lambda rnd: [("q", FROM), ("q", TO), rnd.randrange(-1, 5), b"a\0", b"b\0", b"c\0", b"d\0"], "int", {"DDL_Lookup_MoveTo": step}),
    one("DDL_Lookup_FindMemberDef", 600, definition, lambda rnd: [rnd.choice((name(rnd),) * 9 + (0, b"long" * 99 + b"\0")), ("q", STRUCTS)], "uint64"),
    one("DDL_Lookup_MoveTo", 1200, definition, lambda rnd: [FROM_ARG(rnd), name(rnd), ("q", rnd.choice((0,) + (TO,) * 15))], "int",
        {"DDL_Lookup_FindMemberDef": lookup}, imports=U.TOLOWER),
    one("DDL_Buffer_ReadBits", 400, state(), lambda rnd: [("q", BUFFER), rnd.randrange(-20, 900), rnd.choice((1, 3, 5, 7, 8, 9, 16, 24, 31, 32, rnd.randrange(1, 33)))], "int"),
]
if not MP:
    CASES = []
