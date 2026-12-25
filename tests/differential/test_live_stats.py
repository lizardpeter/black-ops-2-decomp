"""live/live_stats.cpp LiveStats_SetStatChangedInternal (Store MP 140591C60, ZM 140592E40).

The host-to-client stat-update reader compared against the Store's own code, on both builds. Each message is a run of
fields (2-byte little-endian field id, 1-byte size, size bytes); the reader writes each field into the DDL stats
buffer and, when the message ends with isMoreComing == 0, runs the anti-cheat pass over s_statDeltas. Every external
is faked: the gate (CanPerformStatOperation, VerifyStatsPresent, GetStatsBuffer) opens and hands back a buffer in
OBJECTS; DDL_ReadValueInternal / SecurityErrorDetected / StoreOriginalValues are observed. The per-field DDL writes are the
reconstruction's own (DDL_Buffer_WriteBits), so the buffer writes are compared. Only valid field sizes
(<= sizeof(tmpData)) are used; the B0148 overflow is exercised in tests/enhanced/test_live_stats.py. s_statDeltas is
given rows in use whose states can be read, or can't for each reason DDL_GetValue tests, whose old values and limits are
around the value read.
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH, INT_REGS64
from store_globals import store_build

BUILD = store_build()
BUILDS = ["t6mp_msstore", "t6zm_msstore"]

MEMBER = OBJECTS + 0x50000
MSG = SCRATCH + 0x40000
BUFFER = OBJECTS + 0x40000

# per-build global addresses: the session-mode flag(s), the MSG_Init flag, the stat-delta table, the online-stats
# dvar, and the _BigShort function pointer the field-id read goes through (the game sets it to ShortNoSwap).
ADDR = {
    "t6mp_msstore": dict(msginit=0x143FCE19C, deltas=0x144273300, dvar=0x1425A1F48,
                         bigshort=0x1441C4FA8, noswap=0x140471A70, zm=False, flags=0x143ED9A14),
    "t6zm_msstore": dict(msginit=0x143FCC21C, deltas=0x144271380, dvar=0x14259FFC8,
                         bigshort=0x1441C3028, noswap=0x140472760, zm=True,
                         flags_a=0x143ED62A4, flags_b=0x143ED7A94),
}
rng = random.Random(0xB0148)


def message(fields):
    out = bytearray()
    for field_id, data in fields:
        out += struct.pack("<H", field_id & 0xFFFF)  # the reader reads the id as a little-endian word (ShortNoSwap)
        out += struct.pack("B", len(data))
        out += bytes(data)
    return bytes(out)


def field_sets():
    out = [
        [(0, [1])],
        [(1, [0xAB])],
        [(5, list(range(8)))],
        [(0x30, [rng.randrange(256) for _ in range(0x3D)])],      # a full-width field
        [(i, [rng.randrange(256) for _ in range(i % 7 + 1)]) for i in range(6)],
        [(0x12, [9, 9, 9]), (0x25, [1]), (3, list(range(20)))],
    ]
    for _ in range(24):
        n = rng.randint(1, 5)
        out.append([(rng.randrange(0x38), [rng.randrange(256) for _ in range(rng.randint(1, 0x3D))])
                    for _ in range(n)])
    return out


def delta_rows(seed):
    """s_statDeltas: state (0x20), old value, report, clamp and drop limits, isValid, isValueValid, two columns"""
    r = random.Random(seed)
    rows = bytearray(64 * 0x48)
    for i in r.sample(range(64), 12) + [0, 63]:
        offset, member = r.choice((3, 40, 999, 1000)), r.choice((MEMBER, MEMBER, MEMBER, MEMBER + 0x30, 0))
        rows[i * 0x48:(i + 1) * 0x48] = struct.pack(
            "<iiQQi4x7i2B2xii", offset, -1, member, MEMBER + 0x80, 7, r.randrange(90, 111), 1, 2, 3, 4,
            r.choice((0, -5, -5, 3)), r.choice((0, 5, 5, -3)), r.random() < 0.9, r.random() < 0.9, 5, 6)
    return bytes(rows)


def setup(build, data, seed=None):
    a = ADDR[build]

    def run(w):
        w.write(BUFFER, bytes(0x400))
        w.write(MSG, data)
        w.write(MEMBER, struct.pack("<QiiiiIIIiii", 0, 32, 0, 3, 0, 0, 0, 0, 1, 0, 0))
        w.write(MEMBER + 0x30, struct.pack("<QiiiiIIIiii", 0, 32, 0, 8, 0, 0, 0, 0, 1, 0, 0))
        w.write(MEMBER + 0x80, struct.pack("<ii", 1, 1000))
        w.write(a["deltas"], bytes(64 * 0x48) if seed is None else delta_rows(seed))
        w.u32(a["msginit"], 1)
        w.write(a["dvar"], struct.pack("<Q", 0))
        w.write(a["bigshort"], struct.pack("<Q", a["noswap"]))
        if a["zm"]:
            w.write(a["flags_a"], bytes([0]))  # bit 0x20 clear
            w.write(a["flags_b"], bytes([4]))  # bit 0x04 set
        else:
            w.u32(a["flags"], 0)
            w.write(a["flags"], bytes([4]))    # bit 0x04 set, bit 0x08 clear
    return run


def inputs(build):
    out = []
    for fields in field_sets():
        data = message(fields)
        for more in (1, 0):  # isMoreComing: 1 skips the anti-cheat tail, 0 runs it (over zeroed rows)
            out.append({"args": [0, MSG, len(data), more], "setup": setup(build, data)})
    data = message([(0, [1])])
    out += [{"args": [0, MSG, len(data), 0], "setup": setup(build, data, seed)} for seed in range(40)]
    return out


def read_value(mu):
    """DDL_ReadValueInternal(state, offset, result, buffer): 100 plus or minus a few, or nothing"""
    offset = mu.reg_read(x86.UC_X86_REG_EDX)
    if offset == 40:
        return 0
    mu.mem_write(mu.reg_read(x86.UC_X86_REG_R8), struct.pack("<i", 97 + offset % 7))
    return 1


def stats_buffer(mu):
    """1405A42E0 (ecx controller, edx location, r8b create): the buffer of location 0 or 1, none for one it doesn't
    know. Answering whatever the arguments hid a call with the server's five."""
    location = mu.reg_read(x86.UC_X86_REG_EDX)
    return BUFFER if location in (0, 1) and mu.reg_read(x86.UC_X86_REG_R8B) == 1 else 0


FAKES = {
    "LiveStats_CanPerformStatOperation": lambda mu: 1,
    "LiveStorage_VerifyStatsPresent": lambda mu: 1,
    "LiveStorage_GetStatsBufferWithCaller": stats_buffer,
    "DDL_ReadValueInternal": read_value,
    "LiveStats_SecurityErrorDetected": lambda mu: None,
    "LiveStats_StoreOriginalValues": lambda mu: None,
}
OBSERVE = {"LiveStats_StoreOriginalValues": "iq", "LiveStats_SecurityErrorDetected": "i", "DDL_ReadValueInternal": "qixq"}

CASES = [{"name": "LiveStats_SetStatChangedInternal", "ret": "void", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
