"""DynEntity/DynEntity_gamestate.cpp: DynEnt_ReadGameState (Store MP 140233D40, ZM 140232510).

The Store inlines the DynEnt_Get* helpers into the gamestate reader. One record is a short id (0xffff ends the
list), three 32-bit origin floats, four quaternion bytes (normalized in place), an inPhysics bit and, when set, six
32-bit velocity floats. The original uses the id as an index with no range check; the in-range records are compared
here, and the out-of-range attack is in tests/enhanced/test_dynentity_gamestate.py.
"""
import struct

from harness import OBJECTS, SCRATCH
from store_globals import at, store_build
from test_partyhost import common_setup

BUILD = store_build()
BUILDS = [BUILD]
MSG = OBJECTS + 0x90000
DATA = SCRATCH + 0x40000
CM = at(0x141EF8680)
DEFS0 = OBJECTS + 0x10000
DEFS1 = OBJECTS + 0x30000
POSES0 = OBJECTS + 0x50000
POSES1 = OBJECTS + 0x60000
CLIENTS0 = OBJECTS + 0x70000
CLIENTS1 = OBJECTS + 0x80000
RIGID = OBJECTS + 0x90000
PHYS = OBJECTS + 0xA0000
ORIGINAL = 2
COUNT0 = ORIGINAL + 0x100
COUNT1 = 0x20
MODEL = ORIGINAL + 0x100
BRUSH = ORIGINAL + 0x100


def float_bits(f):
    return struct.unpack("<I", struct.pack("<f", f))[0]


def write_bits(buf, bit, value, bits):
    for i in range(bits):
        if (value >> i) & 1:
            pos = bit + i
            buf[pos // 8] |= 1 << (pos % 8)


def record(entity_id, origin=(1.5, -2.25, 3.0), quat=(0x80, 0x80, 0x80, 0x80), *, physics=None, terminator=True):
    out = bytearray()
    out += struct.pack("<h", entity_id)
    for f in origin:
        out += struct.pack("<I", float_bits(f))
    out += bytes(quat)
    if physics is None:
        out += b"\0"
        if terminator:
            out += struct.pack("<H", 0xFFFF)
        return bytes(out)
    # inPhysics = 1 at byte 18 bit 0; velocities start at bit 145
    while len(out) < 45:
        out.append(0)
    out[18] |= 1
    bit = 18 * 8 + 1
    for f in physics:
        write_bits(out, bit, float_bits(f), 32)
        bit += 32
    # readcount after six 32-bit reads is 43; the next MSG_ReadShort reads there
    if terminator:
        out[43:45] = struct.pack("<H", 0xFFFF)
    return bytes(out[:45 if terminator else 43])


def write_msg(w, data):
    w.write(DATA, data)
    w.write(MSG, struct.pack("<iiQQiiiiiiii", 0, 1, DATA, 0, len(data), len(data), 0, 0, 0, 0, 0, 0))


def setup(data, *, local_client=0, phys_for=None, orig=ORIGINAL, count0=COUNT0, count1=COUNT1):
    def run(w):
        common_setup(w)
        w.write(CM + 0x1B0, struct.pack("<H", orig))
        w.write(CM + 0x1B2, struct.pack("<HH", count0, count1))
        w.write(CM + 0x1C0, struct.pack("<QQ", DEFS0, DEFS1))
        w.write(CM + 0x1D0, struct.pack("<QQ", POSES0, POSES1))
        w.write(CM + 0x1E0, struct.pack("<QQ", CLIENTS0, CLIENTS1))
        w.write(DEFS0, bytes(0x120 * 0x70))
        w.write(DEFS1, bytes(0x40 * 0x70))
        w.write(POSES0, bytes(0x120 * 0x20))
        w.write(POSES1, bytes(0x40 * 0x20))
        w.write(CLIENTS0, bytes(0x120 * 0x18))
        w.write(CLIENTS1, bytes(0x40 * 0x18))
        w.write(RIGID, bytes(0x200))
        w.write(PHYS, struct.pack("<Q", RIGID))
        # Point the entry's client at an existing physics object or leave it null (so the fake constructor runs).
        if phys_for is not None:
            if phys_for < orig + 0x100:
                base, index = CLIENTS0, phys_for
            else:
                base, index = CLIENTS1, phys_for - orig - 0x100
            w.ptr(base + index * 0x18, PHYS)
        write_msg(w, data)
    return run


def inputs():
    out = []
    cases = [
        (0, None, {}, {}),
        (1, None, {}, {}),
        (0x101, None, {}, {}),
        (MODEL, None, {}, {}),
        (MODEL + 1, None, {}, {}),
        (0, (0.0, 0.0, 0.0), (0x80, 0x80, 0x80, 0x80), {}),
        (1, (-128.5, 256.25, 1e-3), (0x00, 0x40, 0xC0, 0xFF), {}),
        (MODEL, None, {}, {"local_client": 1}),
        (MODEL, (1.0, 2.0, 3.0), (0x81, 0x7F, 0x80, 0x80), {}),
    ]
    for entity_id, origin, quat, opts in cases:
        data = record(entity_id, origin or (1.5, -2.25, 3.0), quat or (0x80, 0x80, 0x80, 0x80))
        out.append({"args": [MSG, opts.get("local_client", 0)], "setup": setup(data, **opts)})
    # one four-byte quaternion normalization case that keeps the pose non-zero
    data = record(1, (4.5, 5.5, 6.5), (0x40, 0x41, 0x3F, 0x42))
    out.append({"args": [MSG, 0], "setup": setup(data)})
    # physics paths: existing physObj, and constructor path through the fake
    for entity_id, existing in ((0, True), (MODEL, False), (MODEL + 1, True)):
        data = record(entity_id, (1.0, 2.0, 3.0), (0x80, 0x80, 0x80, 0x80),
                      physics=(1.5, -2.5, 3.5, -4.5, 5.5, -6.5))
        out.append({"args": [MSG, 0], "setup": setup(data, phys_for=entity_id if existing else None)})
    return out


def fake_create(mu):
    # DynEntCl_CreatePhysObj is only observed for its returned pointer here; the test puts the rigid-body object there.
    return PHYS


CASES = [{"name": "DynEnt_ReadGameState", "ret": "void", "builds": BUILDS, "inputs": inputs(),
          "fakes": {"DynEntCl_CreatePhysObj": fake_create}}]
