"""live/live_stats.cpp LiveStats_SetStatChangedInternal (Store MP 140591C60).

The host-to-client stat-update reader compared against the Store's own code. Each message is a run of fields
(2-byte big-endian field id, 1-byte size, size bytes); the reader writes each field into the DDL stats buffer and,
when the message ends with isMoreComing == 0, runs the anti-cheat pass over s_statDeltas. Every external is faked:
the gate (CanPerformStatOperation, VerifyStatsPresent, GetStatsBuffer) opens and hands back a buffer in OBJECTS;
DDL_GetValue / SecurityErrorDetected / StoreOriginalValues are observed. DDL_SetRawBytes (the per-field writer) is
the reconstruction's own, so the buffer writes are compared. Only valid field sizes (<= sizeof(tmpData)) are used;
the B0148 overflow is exercised in tests/enhanced/test_live_stats.py. s_statDeltas is zeroed, so the anti-cheat loop
skips every row and only StoreOriginalValues is called.
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH, INT_REGS64
from store_globals import store_build

BUILD = store_build()
BUILDS = [BUILD]

MSG = SCRATCH + 0x40000
BUFFER = OBJECTS + 0x40000
SESSION_FLAGS = 0x143ED9A14
MSG_INIT = 0x143FCE19C
STAT_DELTAS = 0x144273300
DISABLE_DVAR = 0x1425A1F48
BIGSHORT_PTR = 0x1441C4FA8
SHORT_NOSWAP = 0x140471A70  # a valid short->short fn; the field id only needs both sides to agree
rng = random.Random(0xB0148)

STATE = {}


def _a64(mu, i):
    if i < 4:
        return mu.reg_read(INT_REGS64[i])
    sp = mu.reg_read(x86.UC_X86_REG_RSP)
    return struct.unpack("<Q", bytes(mu.mem_read(sp + 8 + 8 * i, 8)))[0]


def fake_get_buffer(mu):
    return BUFFER


FAKES = {
    "LiveStats_CanPerformStatOperation": lambda mu: 1,
    "LiveStorage_VerifyStatsPresent": lambda mu: 1,
    "LiveStorage_GetStatsBufferWithCaller": fake_get_buffer,
    "DDL_GetValue": lambda mu: 0,
    "LiveStats_SecurityErrorDetected": lambda mu: None,
    "LiveStats_StoreOriginalValues": lambda mu: None,
}
OBSERVE = {"LiveStats_StoreOriginalValues": "iq", "LiveStats_SecurityErrorDetected": "i", "DDL_GetValue": "qqq"}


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


def setup(data, more):
    def run(w):
        w.write(BUFFER, bytes(0x400))
        w.write(MSG, data)
        w.write(STAT_DELTAS, bytes(64 * 0x48))
        w.u32(SESSION_FLAGS & ~3, 0)  # keep the dword clean, then set the flag byte
        w.write(SESSION_FLAGS, bytes([4]))
        w.u32(MSG_INIT, 1)
        w.write(DISABLE_DVAR, struct.pack("<Q", 0))
        w.write(BIGSHORT_PTR, struct.pack("<Q", SHORT_NOSWAP))
    return run


def inputs():
    out = []
    for fields in field_sets():
        data = message(fields)
        for more in (1, 0):  # isMoreComing: 1 skips the anti-cheat tail, 0 runs it (over zeroed rows)
            out.append({"args": [0, MSG, len(data), more], "setup": setup(data, more)})
    return out


CASES = [{"name": "LiveStats_SetStatChangedInternal", "ret": "void", "builds": BUILDS,
          "fakes": FAKES, "observe": OBSERVE, "inputs": inputs()}]
