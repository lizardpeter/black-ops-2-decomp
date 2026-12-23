"""live/live_stats.cpp LiveStats_SetStatChangedInternal (Store MP 140591C60, ZM 140592E40).

The host-to-client stat-update reader compared against the Store's own code, on both builds. Each message is a run of
fields (2-byte little-endian field id, 1-byte size, size bytes); the reader writes each field into the DDL stats
buffer and, when the message ends with isMoreComing == 0, runs the anti-cheat pass over s_statDeltas. Every external
is faked: the gate (CanPerformStatOperation, VerifyStatsPresent, GetStatsBuffer) opens and hands back a buffer in
OBJECTS; DDL_GetValue / SecurityErrorDetected / StoreOriginalValues are observed. The per-field DDL writes are the
reconstruction's own (DDL_Buffer_WriteBits), so the buffer writes are compared. Only valid field sizes
(<= sizeof(tmpData)) are used; the B0148 overflow is exercised in tests/enhanced/test_live_stats.py. s_statDeltas is
zeroed, so the anti-cheat loop skips every row and only StoreOriginalValues is called. The loop body (DDL_GetValue
compare) needs a valid DDL schema to run without faulting, so its field offsets are reconstructed from the server,
not differentially run here.
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH, INT_REGS64
from store_globals import store_build

BUILD = store_build()
BUILDS = ["t6mp_msstore", "t6zm_msstore"]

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


def setup(build, data):
    a = ADDR[build]

    def run(w):
        w.write(BUFFER, bytes(0x400))
        w.write(MSG, data)
        w.write(a["deltas"], bytes(64 * 0x48))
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
    return out


def stats_buffer(mu):
    """1405A42E0 (ecx controller, edx location, r8b create): the buffer of location 0 or 1, none for one it doesn't
    know. Answering whatever the arguments hid a call with the server's five."""
    location = mu.reg_read(x86.UC_X86_REG_EDX)
    return BUFFER if location in (0, 1) and mu.reg_read(x86.UC_X86_REG_R8B) == 1 else 0


FAKES = {
    "LiveStats_CanPerformStatOperation": lambda mu: 1,
    "LiveStorage_VerifyStatsPresent": lambda mu: 1,
    "LiveStorage_GetStatsBufferWithCaller": stats_buffer,
    "DDL_GetValue": lambda mu: 0,
    "LiveStats_SecurityErrorDetected": lambda mu: None,
    "LiveStats_StoreOriginalValues": lambda mu: None,
}
OBSERVE = {"LiveStats_StoreOriginalValues": "iq", "LiveStats_SecurityErrorDetected": "i", "DDL_GetValue": "qqq"}

CASES = [{"name": "LiveStats_SetStatChangedInternal", "ret": "void", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
