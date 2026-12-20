"""qcommon/msg.cpp MSG_ReadDeltaEntity (Store MP 1403B0B20, ZM 1403B0E60).

The client's entity delta reader against the Store's own code, on both builds, with the exe's own MSG_ReadBit,
MSG_ReadBits and MSG_ReadByte. The field-list getter is faked to hand back a test NetFieldList in OBJECTS (fields with
chosen bit widths, baseline rows of changed-field bits); MSG_ReadDeltaField and MSG_CopyFieldOver are faked and
observed, and the MSG_ReadDeltaField fake moves its msg_t's readcount on so the copy of the message back into msg is
checked. The messages are built by a writer that mirrors the reader's two cursors (bits from bit, bytes and new bit
bytes from readcount). Only well-formed messages are used: a baseline index below bitFields.count and changed-field
bits below the field count. The out-of-range forms (records/bugs.tsv B0160) are exercised in
tests/enhanced/test_msg_read_delta_entity.py.
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
DEMO_STATE = {"t6mp_msstore": 0x1425A3308, "t6zm_msstore": 0x1425A1388}  # demo.state

DATA = SCRATCH + 0x50000
LIST = OBJECTS + 0x50000
FIELDS = LIST + 0x100
ROWS = LIST + 0x1000
NETFIELD_SIZE = 0x18

rng = random.Random(0xB0160)


class Writer:
    """Writes what MSG_ReadBit / MSG_ReadBits / MSG_ReadByte will read back, cursor for cursor."""

    def __init__(self):
        self.buf = bytearray(0x400)
        self.readcount = 0
        self.bit = 0

    def bit_(self, v):
        if self.bit & 7 == 0:
            self.bit = self.readcount * 8
            self.readcount += 1
        if v:
            self.buf[self.bit >> 3] |= 1 << (self.bit & 7)
        self.bit += 1

    def bits(self, v, n):
        for i in range(n):
            self.bit_((v >> i) & 1)

    def byte(self, v):
        self.buf[self.readcount] = v & 0xFF
        self.readcount += 1

    def rice(self, v, mbits):
        for _ in range(v >> mbits):
            self.bit_(1)
        self.bit_(0)
        self.bits(v & ((1 << mbits) - 1), mbits)

    def data(self):
        return bytes(self.buf[:self.readcount])


class Schema:
    def __init__(self, count, rows, rowsize, mbits):
        self.count = count
        self.rowsize = rowsize
        self.mbits = mbits
        self.rows = rows  # list of lists of words
        self.bits = [rng.choice([-0x42, -0x41, -0x3D, -0x3C, 0, 1, 8, 16, 32, -100]) for _ in range(count)]

    def write(self, w):
        w.write(LIST, struct.pack("<QI", FIELDS, self.count) + bytes(0xC) +
                struct.pack("<QIII", ROWS, self.rowsize, len(self.rows), self.mbits) + bytes(4))
        for i, b in enumerate(self.bits):
            w.write(FIELDS + i * NETFIELD_SIZE, struct.pack("<QQiI", 0, 0, b, 0))
        out = bytearray()
        for row in self.rows:
            out += struct.pack("<%dI" % self.rowsize, *row)
        w.write(ROWS, bytes(out))


def random_schema():
    count = rng.choice([1, 2, 5, 31, 32, 33, 64, 80, 96, 127, 128])
    rowsize = (count + 31) // 32 + rng.choice([0, 0, 1])
    rowsize = min(max(rowsize, 1), 4)
    nrows = rng.randint(1, 9)
    mbits = rng.choice([0, 1, 2, 3])
    rows = [[rng.getrandbits(32) for _ in range(rowsize)] for _ in range(nrows)]
    return Schema(count, rows, rowsize, mbits)


def delta_message(schema):
    """A delta: flags, maybe an eType byte, a baseline row, then changed-field toggles in increasing order."""
    w = Writer()
    w.bit_(0)  # not removed
    w.bit_(1)  # has a delta
    w.bit_(rng.randrange(2))  # justUnlinked
    if rng.randrange(2):
        w.bit_(1)
        w.byte(rng.randrange(0x18))
    else:
        w.bit_(0)
    w.rice(rng.randrange(len(schema.rows)), schema.mbits)
    toggles = sorted(rng.sample(range(schema.count), rng.randint(0, min(schema.count, 12))))
    w.bit_(1 if toggles else 0)
    last = 0
    for i, t in enumerate(toggles):
        w.rice(t - last, 3)
        last = t + 1
        w.bit_(1 if i + 1 < len(toggles) else 0)
    return w.data()


def msg_bytes(size, split=None):
    # overflowed, readOnly, data, splitData, maxsize, cursize, splitSize, readcount, bit, lastEntityRef, flush, netid.
    # A split message keeps its tail in splitData; pointing splitData at the rest of the same bytes reads the same.
    cursize, splitdata, splitsize = (size, 0, 0) if split is None else (split, DATA + split, size - split)
    return struct.pack("<iiQQiiiiiiii", 0, 1, DATA, splitdata, 0x400, cursize, splitsize, 0, 0, 7, 0, 0)


def entity(seed):
    # a previous state: random fields, but a real entity type (a decoded eType is a byte, so never negative)
    r = random.Random(seed)
    out = bytearray(r.randrange(256) for _ in range(0xF8))
    out[0xD8:0xDA] = struct.pack("<h", r.randrange(0x18))
    return bytes(out)


def inputs(build):
    out = []

    def case(schema, data, playing, seed, number, split=None):
        def setup(w):
            schema.write(w)
            w.write(DATA, data + bytes(0x10))
            w.u32(DEMO_STATE[build], 2 if playing else 0)
        out.append({"args": [msg_bytes(len(data), split), rng.randrange(1 << 20), entity(seed), bytes(0xF8), number],
                    "setup": setup})

    simple = Schema(8, [[0x0F], [0xF0]], 1, 1)
    for first in ([1], [0, 0]):  # removed; no delta (from copied)
        w = Writer()
        for b in first:
            w.bit_(b)
        case(simple, w.data(), False, 1, 3)
    for i in range(60):
        schema = random_schema()
        data = delta_message(schema)
        case(schema, data, i % 3 == 0, i, rng.randrange(0x400))
        if i % 4 == 0:  # the same message split between data and splitData (bit and byte reads from splitData)
            case(schema, data, False, i, 5, split=rng.randint(1, max(1, len(data) - 1)))
    return out


def read_delta_field(mu):
    # moves the copied msg_t on, so the copy back into msg is compared
    p = mu.reg_read(x86.UC_X86_REG_RCX)
    rc = struct.unpack("<i", bytes(mu.mem_read(p + 0x24, 4)))[0]
    mu.mem_write(p + 0x24, struct.pack("<i", rc + 1))
    return None


FAKES = {
    "MSG_GetStateFieldListForEntityType": lambda mu: LIST,
    "MSG_ReadDeltaField": read_delta_field,
    "MSG_CopyFieldOver": lambda mu: None,
}
OBSERVE = {"MSG_GetStateFieldListForEntityType": "ib", "MSG_ReadDeltaField": "xixxqib", "MSG_CopyFieldOver": "qxxi"}

CASES = [{"name": "MSG_ReadDeltaEntity", "ret": "int", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
