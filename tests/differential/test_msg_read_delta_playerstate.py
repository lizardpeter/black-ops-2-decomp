"""qcommon/msg_mp.cpp MSG_ReadDeltaPlayerstate (Store MP 1403B1150, ZM 1403B1490).

The local player's state delta reader against the Store's own code, on both builds, with the exe's own MSG_ReadBit,
MSG_ReadBits, MSG_ReadShort, MSG_ReadLong, MSG_ReadByte and MSG_CopyFieldOver. MSG_GetNetFieldList is faked: the
player-state list (type 4) is a test list (fields of 4 bytes with chosen change hints, with or without baseline rows),
any other type is the game's own list, read from the same tables the original's inlined lookup reads. MSG_ReadDeltaField
(per field), MSG_ReadDeltaFields (per objective) and MSG_ReadDeltaHudElems are faked and observed. The client's archive
of predicted origins is a test ring (cl_maxLocalClients 1, `clients` placed so its clientArchive lands in OBJECTS), so
both the found and the not-found copies run. Messages come from test_msg_read_delta_entity.Writer and cover every
section: the two field encodings, the predicted origin and vehicle, stats, held weapons (including the demo-version
option width), ammo, objectives and HUD elements. Only well-formed messages are used (indices in range, a message that
does not run out, except in the objectives, where nothing loops on it); the others (records/bugs.tsv B0162) are in
tests/enhanced/test_msg_read_delta_playerstate.py. Branches not reached: the stats byte read from splitData or past
the end and the inlined ammo bit reads past the end (the original then never leaves the ammo loop), the demo-version
Com_Error, and a field count of -1.
"""
import random
import struct

from harness import OBJECTS, SCRATCH
from test_msg_read_delta_entity import Writer

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
ADDR = {
    "t6mp_msstore": dict(state=0x1425A3308, version=0x1425C335C, clients=0x140E61BF8, max=0x140E5CA9C,
                         other=0x140900710, demo_lists=0x1408FCA60,
                         swaps=((0x1441C4FA8, 0x140471A70), (0x1441C4FA0, 0x140471A80))),
    "t6zm_msstore": dict(state=0x1425A1388, version=0x1425C13DC, clients=0x140E5FC78, max=0x140E5AB1C,
                         other=0x1408FE710, demo_lists=0x1408FAA60,
                         swaps=((0x1441C3028, 0x140472760), (0x1441C3020, 0x140472770))),
}
DATA = SCRATCH + 0x50000
LIST = OBJECTS + 0x80000
FIELDS = LIST + 0x100
ROWS = LIST + 0x2000
ARCHIVE = OBJECTS + 0x90000            # clients->clientArchive
CLIENTS = ARCHIVE - 0x44AC8            # the clientActive_t the archive belongs to (only the archive is read)
ARCHIVE_INDEX = CLIENTS + 0x4C2C8
PS = 0x2A08
NO_VEHICLE = 0x3FF

rng = random.Random(0xB0162)


def write_skip4(w, skip):
    # inverse of the inlined MSG_ReadNumFieldsSkipped(msg, 4)
    if skip == 1 and rng.randrange(2):
        w.bit_(1)
        return
    w.bit_(0)
    rest = skip - 1
    while rest >= 15:
        w.bits(15, 4)
        rest -= 15
    w.bits(rest, 4)


def rice(w, value, mbits):
    for _ in range(value >> mbits):
        w.bit_(1)
    w.bit_(0)
    w.bits(value & ((1 << mbits) - 1), mbits)


class Schema:
    def __init__(self, count, rows=None, mbits=0):
        self.count = count
        self.rows = rows  # None: no baseline rows (the last-changed encoding only)
        self.mbits = mbits
        self.rowsize = (count + 31) // 32 if rows is not None else 0
        self.hints = [rng.choice([0, 0, 2, 3, 6]) for _ in range(count)]
        self.sizes = [rng.choice([4, 4, 1, 2, 8, 3, 0, 5, 6]) for _ in range(count)]  # MSG_CopyFieldOver copies 1/2/4/8
        self.discard = False  # write a last-changed index past numFields + 1 (the original discards the message)

    def write(self, w):
        w.write(LIST, struct.pack("<QI", FIELDS, self.count) + bytes(0xC) +
                struct.pack("<QIII", ROWS if self.rows is not None else 0, self.rowsize,
                            len(self.rows or []), self.mbits) + bytes(4))
        for i, h in enumerate(self.hints):
            # name, offset, size, bits, changeHints: fields 8 bytes apart over the objectives' part of the state
            w.write(FIELDS + i * 0x18, struct.pack("<QiiiB3x", 0, 0x600 + 8 * i, self.sizes[i], 0, h))
        if self.rows:
            w.write(ROWS, b"".join(struct.pack("<%dI" % self.rowsize, *r) for r in self.rows))


def fields_part(w, schema, flags):
    """the field encoding; flags: recvOrigin, recvVehicle bits already written"""
    if schema.rows is not None and rng.randrange(4):
        w.bit_(1)
        rice(w, rng.randrange(len(schema.rows)), schema.mbits)
        toggles = sorted(rng.sample(range(schema.count), rng.randint(0, min(schema.count, 10))))
        w.bit_(1 if toggles else 0)
        last = 0
        for i, t in enumerate(toggles):
            rice(w, t - last, 3)
            last = t + 1
            w.bit_(1 if i + 1 < len(toggles) else 0)
        return
    if schema.rows is not None:
        w.bit_(0)
    total = schema.count + 1
    if schema.discard:
        w.bits((1 << total.bit_length()) - 1, total.bit_length())
        return
    changed = sorted(rng.sample(range(schema.count), rng.randint(0, min(schema.count, 10))))
    lc = changed[-1] + 1 if changed else 0
    w.bits(lc, total.bit_length())
    prev = -1
    for c in changed:
        write_skip4(w, c - prev)
        prev = c


def rest(w, sections):
    # stats
    if "stats" in sections:
        w.bit_(1)
        v = rng.randrange(16)
        w.bits(v, 4)
        for b in range(3):
            if v & (1 << b):
                w.byte(rng.randrange(256))
                w.byte(rng.randrange(256))
        if v & 8:
            w.byte(rng.randrange(256))
    else:
        w.bit_(0)
    # held weapons
    if "weapons" in sections:
        w.bit_(1)
        for _ in range(15):
            if not rng.randrange(3):
                w.bit_(0)
                continue
            w.bit_(1)
            for width in (26, 4, sections["weapons"]):
                if rng.randrange(2):
                    w.bit_(1)
                    w.bits(rng.getrandbits(width), width)
                else:
                    w.bit_(0)
            if rng.randrange(2):
                w.bit_(1)
                # the pattern -1 (a NaN) is MSG_ReadFloat's overrun: it marks the message overflowed
                for b in (b"\xff" * 4 if not rng.randrange(6) else struct.pack("<f", rng.uniform(-2, 2))):
                    w.byte(b)
            else:
                w.bit_(0)
            for width in (32, 3):
                if rng.randrange(2):
                    w.bit_(1)
                    w.bits(rng.getrandbits(width), width)
                else:
                    w.bit_(0)
            for _ in range(4):
                w.bit_(rng.randrange(2))
    else:
        w.bit_(0)
    # ammo not in clip, ammo in clip: (index < 15, 10-bit count) pairs
    for _ in range(2):
        for _ in range(rng.randint(0, 4) if "ammo" in sections else 0):
            w.bit_(1)
            w.bits(rng.randrange(15), 4)
            w.bits(rng.getrandbits(10), 10)
        w.bit_(0)
    # objectives: 32 states (MSG_ReadDeltaFields is faked and reads nothing)
    if "objectives" in sections:
        w.bit_(1)
        for _ in range(32):
            w.bits(rng.randrange(8), 3)
    else:
        w.bit_(0)
    w.bit_(1 if "hud" in sections else 0)


def msg_bytes(size, split=None):
    # a split message keeps its tail in splitData: pointing it at the rest of the same bytes reads the same
    cursize, splitdata, splitsize = (size, 0, 0) if split is None else (split, DATA + split, size - split)
    return struct.pack("<iiQQiiiiiiii", 0, 1, DATA, splitdata, 0x800, cursize, splitsize, 0, 0, 7, 0, 0)


def state(seed, command_time, vehicle):
    r = random.Random(seed)
    out = bytearray(r.getrandbits(8) for _ in range(PS))
    out[0:4] = struct.pack("<i", command_time)
    out[0x14C:0x150] = struct.pack("<i", vehicle)
    return bytes(out)


def archive_bytes(seed, times):
    r = random.Random(seed)
    out = bytearray()
    for t in times:
        out += struct.pack("<i", t) + bytes(r.getrandbits(8) for _ in range(0x74))
    return bytes(out)


def swaps(m, build):
    # _BigShort / _BigLong, which MSG_ReadShort and MSG_ReadLong call through: the game sets them to the no-swap ones
    for slot, fn in ADDR[build]["swaps"]:
        m.write(slot, struct.pack("<Q", fn))


def get_list(build):
    a = ADDR[build]

    def fake(mu):
        from unicorn import x86_const as x86
        kind = mu.reg_read(x86.UC_X86_REG_RCX) & 0xFFFFFFFF
        playing = mu.reg_read(x86.UC_X86_REG_RDX) & 0xFF
        if kind == 4:
            return LIST
        if playing:
            version = struct.unpack("<i", bytes(mu.mem_read(a["version"], 4)))[0]
            table = struct.unpack("<Q", bytes(mu.mem_read(a["demo_lists"] + 8 * (13 - version), 8)))[0]
            return table + 0x30 * kind
        return a["other"] + 0x30 * kind
    return fake


def inputs(build):
    a = ADDR[build]
    out = []

    def case(schema, sections, recv_origin, recv_vehicle, times, archive_index, command_time, vehicle, from_null=False,
             playing=False, version=13, local=0, split=None, cut=None):
        w = Writer()
        w.bit_(recv_origin)
        w.bit_(recv_vehicle)
        fields_part(w, schema, None)
        rest(w, sections)
        data = w.data()
        if cut is not None:  # the message ends early (only where nothing loops on a read past the end)
            data = data[:cut(len(data))]
        arch = archive_bytes(len(out), times)
        seed = len(out)

        def setup(m):
            schema.write(m)
            m.write(DATA, data + bytes(0x10))
            m.u32(a["state"], 2 if playing else 0)
            m.u32(a["version"], version)
            m.u32(a["max"], 1)
            m.write(a["clients"], struct.pack("<Q", CLIENTS))
            m.write(ARCHIVE, arch)
            m.u32(ARCHIVE_INDEX, archive_index)
            swaps(m, build)
        out.append({"args": [local, msg_bytes(len(data), None if split is None else split(len(data))), 777, 0 if from_null else state(seed, command_time, vehicle),
                             bytes(PS), 1 if rng.randrange(2) else 0, 0xFFFFFFFF], "setup": setup})

    all_sections = {"stats": 1, "weapons": 27, "ammo": 1, "objectives": 1, "hud": 1}
    ring = [1000 + 10 * i for i in range(256)]
    for i in range(40):
        count = rng.choice([1, 5, 31, 32, 33, 60, 90])
        rows = [[rng.getrandbits(32) for _ in range((count + 31) // 32)] for _ in range(rng.randint(1, 6))]
        schema = Schema(count, rows if rng.randrange(3) else None, rng.choice([0, 1, 2]))
        sections = {k: v for k, v in all_sections.items() if rng.randrange(3)}
        found = rng.randrange(2)
        case(schema, sections, rng.randrange(2), rng.randrange(2), ring, rng.randrange(256),
             (1000 + 10 * rng.randrange(256) + rng.randrange(10)) if found else 500,
             rng.choice([NO_VEHICLE, 5, 0]))
    schema = Schema(8, [[0xF0F0]], 0)
    case(schema, all_sections, 0, 0, ring, 17, 1200, 3, from_null=True)        # no from: a zeroed local one
    case(schema, {"weapons": 20, "objectives": 1}, 0, 1, ring, 3, 1500, NO_VEHICLE, playing=True, version=1)  # 20 bits
    case(schema, {"weapons": 27, "objectives": 1}, 1, 0, ring, 3, 1500, 9, playing=True, version=5)
    case(schema, all_sections, 0, 0, ring, -100, 500, 9)            # a negative ring position (signed modulo)
    for k in range(12):                                             # split between data and splitData
        case(Schema(30, [[rng.getrandbits(32)]], 1), all_sections, 0, 0, ring, 40, 1500, 9,
             split=lambda n, k=k: max(1, n * (k + 1) // 13))
    # the message runs out in the objectives' states (the HUD bit then reads as -1, which counts as set)
    case(Schema(6, None), {"objectives": 1}, 1, 1, ring, 3, 1500, 9, cut=lambda n: n - 5)
    discard = Schema(9, None)
    discard.discard = True
    case(discard, all_sections, 0, 0, ring, 3, 1500, 9)
    return out


# MSG_GetNetFieldList is not observed: the original inlines the objective list lookup, the reconstruction calls it
OBSERVE = {"MSG_ReadDeltaField": "xixxqib", "MSG_ReadDeltaFields": "xixxiqi",
           "MSG_ReadDeltaHudElems": "xixx"}


def fakes(build):
    return {"MSG_GetNetFieldList": get_list(build), "MSG_ReadDeltaField": lambda mu: None,
            "MSG_ReadDeltaFields": lambda mu: None, "MSG_ReadDeltaHudElems": lambda mu: None}


CASES = [{"name": "MSG_ReadDeltaPlayerstate", "ret": "void", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": fakes(b), "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
