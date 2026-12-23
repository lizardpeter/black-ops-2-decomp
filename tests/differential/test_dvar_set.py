"""Dvar_SetVariant on the Store builds: random dvars of every type, values inside and outside their domain, each source
and protection, compared with the original by everything written and called."""
import random
import struct

from unicorn import x86_const as x86

import symbols
from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
DVAR, VALUE, NAME, CHEATS, HASHES, STRINGS = (OBJECTS + 0x1000 * i for i in range(1, 7))
MAIN = 41  # the main thread's ID
HASH = 0x1234
F = lambda *v: struct.pack(f"<{len(v)}f", *v).ljust(16, b"\0")
DOMAINS = {2: F(-1, 2), 3: F(0, 1), 4: F(0, 1), 5: F(0, 1), 6: struct.pack("<ii8x", -5, 5),
           7: struct.pack("<i4xQ", 3, STRINGS), 10: struct.pack("<qq", -9, 1 << 40), 11: F(0, 1), 12: F(0, 1)}


def value(rng, kind, inside):
    if kind == 1:
        return struct.pack("<B15x", rng.randrange(2))
    if kind == 2:
        return F(rng.choice([-1, 0.5, 2]) if inside else rng.choice([-1.5, 2.5, float("nan")]))
    if kind in (3, 4, 5, 11, 12):
        lanes = {3: 2, 5: 4}.get(kind, 3)
        v = [rng.choice([0, 0.25, 1]) for _ in range(lanes)]
        if not inside:
            v[rng.randrange(lanes)] = rng.choice([-0.5, 1.5])
        return F(*v)
    if kind == 6:
        return struct.pack("<i12x", rng.choice([-5, 0, 5]) if inside else rng.choice([-6, 6, 2**31 - 1]))
    if kind == 7:
        return struct.pack("<i12x", rng.randrange(3) if inside else rng.choice([-1, 3, 99]))
    if kind == 8:
        return struct.pack("<Q8x", STRINGS + 0x100 * rng.randrange(1, 6))
    if kind == 9:
        return struct.pack("<I12x", rng.choice([0, 0xFF00FF00, 0xFFFFFFFF]))
    if kind == 10:
        return struct.pack("<q8x", rng.choice([-9, 4, 1 << 40]) if inside else rng.choice([-10, 1 << 41]))
    return bytes(16)


def address(build, name):
    return symbols.resolve(build, name)[0]


def case(build, rng, n):
    kind = n % 14  # 0 and 13 aren't types
    flags = rng.choice([0, 1, 1 << 4, 1 << 5, 1 << 6, 1 << 7, 1 << 17, 1 << 18, (1 << 5) | (1 << 7)])
    slots = [value(rng, kind, True) for _ in range(3)]  # current, latched, reset: a valid reset (B0173 otherwise)
    if rng.random() < 0.4:
        slots[1] = slots[0]
    new = rng.choice([value(rng, kind, True), value(rng, kind, False), slots[0], slots[2]])
    cheats, can_set, main = rng.randrange(2), rng.randrange(2), rng.randrange(2)
    name = rng.choice([b"sv_test\0"] * 8 + [b"\0", None])

    def setup(w):
        for i in range(6):
            w.write(STRINGS + 0x100 * i, b"text%d\0" % (i // 2))  # equal text at different addresses too
        w.write(NAME, name or b"\0")
        w.write(DVAR, struct.pack("<QQiIiB3x", 0 if name is None else NAME, 0, HASH, flags, kind, 0) + b"".join(slots) +
                DOMAINS.get(kind, bytes(16)) + bytes(8))
        w.write(VALUE, new)
        w.write(CHEATS + 0x20, bytes([cheats]))
        w.write(address(build, "dvar_cheats"), struct.pack("<Q", CHEATS))
        w.write(address(build, "g_dvar_modifiedFlags"), struct.pack("<I", 0x100))
        w.write(address(build, "store_logfile"), struct.pack("<Q", rng_log))
        w.write(address(build, "s_canSetConfigDvars"), bytes([can_set]))
        w.write(address(build, "t6s@qcommon/threads.cpp@@threadId"), struct.pack("<I", MAIN if main else MAIN + 1))
        # two queued calls: the dvar's is the second
        w.write(HASHES + 0x10, struct.pack("<i", 1))
        w.write(HASHES + 0x110, struct.pack("<i", HASH))
        w.write(address(build, "store_14413FEE8"), struct.pack("<i", 2))
        w.write(address(build, "store_1441AFEF0"), struct.pack("<QQQQQQ", 0, 0, HASHES, 0, 0, HASHES + 0x100))
    rng_log = rng.randrange(2)
    return {"args": [DVAR, VALUE, n % 5 % 4], "setup": setup}


def assign(mu):
    """Dvar_AssignCurrentStringValue: the new string, at an address of its own"""
    text = mu.reg_read(x86.UC_X86_REG_R8)
    mu.mem_write(mu.reg_read(x86.UC_X86_REG_RDX), struct.pack("<Q", text + 0x80))


FAKES = {"Dvar_AssignCurrentStringValue": assign, "FreeString": lambda mu: None,
         "Dvar_ValueToString": lambda mu: STRINGS, "Com_sprintf": lambda mu: 0,
         "va": lambda mu: STRINGS}
OBSERVE = {"Dvar_AssignCurrentStringValue": "q", "FreeString": "s", "Dvar_SetLatchedValue": "q", "va": "ss"}
IMPORTS = {"kernel32.dll!GetCurrentThreadId": (lambda m, mu: mu.reg_write(x86.UC_X86_REG_RAX, MAIN), 0)}


def inputs(build):
    rng = random.Random(0x46B300)
    return [case(build, rng, n) for n in range(1400)] + [[0, VALUE, 0]]


CASES = [{"name": "Dvar_SetVariant", "ret": "void", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "imports": IMPORTS, "inputs": inputs(b)}
                       for b in BUILDS}}]
