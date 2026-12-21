"""qcommon/msg_mp.cpp MSG_ReadDeltaHudElems (Store MP 1403B0EF0, ZM 1403B1230).

The HUD element delta reader against the Store's own code, on both builds, with the exe's own MSG_ReadBit and
MSG_ReadBits (MSG_ReadNumFieldsSkipped is inlined there). MSG_GetNetFieldList is faked to hand back a test field list
of a chosen length; MSG_ReadDeltaField and MSG_CopyFieldOver are faked and observed (which element and field each is
given, in order); the 31 destination elements start with chosen types, so the clear of the elements after the last
in use is compared. Messages come from test_msg_read_delta_entity.Writer. Only well-formed messages are used (a last
changed field within the list, skips that land on it); the others (records/bugs.tsv B0163) are in
tests/enhanced/test_msg_read_delta_hudelems.py.
"""
import random
import struct

from harness import OBJECTS, SCRATCH
from test_msg_read_delta_entity import Writer

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
DEMO_STATE = {"t6mp_msstore": 0x1425A3308, "t6zm_msstore": 0x1425A1388}
DATA = SCRATCH + 0x50000
LIST = OBJECTS + 0x70000
FIELDS = LIST + 0x100
HUDELEM = 0x7C
COUNT = 31

rng = random.Random(0xB0163)


def write_skip(w, skip):
    # inverse of the inlined MSG_ReadNumFieldsSkipped(msg, 3)
    if skip == 1 and rng.randrange(2):
        w.bit_(1)
        return
    w.bit_(0)
    rest = skip - 1
    while rest >= 7:
        w.bits(7, 3)
        rest -= 7
    w.bits(rest, 3)


def message(elements):
    """elements: one list of changed field indices per element in use (empty: nothing changed)."""
    w = Writer()
    w.bits(len(elements), 5)
    for changed in elements:
        if not changed:
            w.bits(0, 6)
            continue
        w.bits(changed[-1] + 1, 6)
        prev = -1
        for c in changed:
            write_skip(w, c - prev)
            prev = c
    return w.data()


def msg_bytes(size):
    return struct.pack("<iiQQiiiiiiii", 0, 1, DATA, 0, 0x400, size, 0, 0, 0, 7, 0, 0)


def list_bytes(count):
    return struct.pack("<QI", FIELDS, count) + bytes(0xC) + struct.pack("<QIII", 0, 0, 0, 0) + bytes(4)


def huds(types):
    out = bytearray(HUDELEM * COUNT)
    for i, t in enumerate(types):
        out[i * HUDELEM:(i + 1) * HUDELEM] = bytes(rng.randrange(256) for _ in range(HUDELEM))
        out[i * HUDELEM + 0x70] = t
    return bytes(out)


def inputs(build):
    out = []

    def case(num_fields, elements, types, well_formed=True):
        data = message(elements)

        def setup(w):
            w.write(DATA, data + bytes(0x10))
            w.write(LIST, list_bytes(num_fields))
            w.u32(DEMO_STATE[build], 0)
        out.append({"args": [msg_bytes(len(data)), 1234, huds([rng.randrange(256) for _ in range(COUNT)]),
                             huds(types), ], "setup": setup, "well_formed": well_formed})

    case(20, [], [1] * COUNT)                                   # nothing in use: all 31 cleared
    case(20, [], [1, 1, 0, 1] + [1] * 27)                       # cleared up to the first clear one
    case(20, [[]] * COUNT, [1] * COUNT)                         # all in use, nothing changed
    case(20, [[0], [19], [0, 19]], [3] * 10 + [0] * 21)
    for _ in range(40):
        n = rng.choice([1, 5, 20, 33, 40, 62, 63])
        k = rng.randint(0, COUNT)
        elements = []
        for _ in range(k):
            if rng.randrange(4) == 0:
                elements.append([])
            else:
                elements.append(sorted(rng.sample(range(n), rng.randint(1, min(n, 8)))))
        types = [rng.choice([0, 1, 1, 2, 5]) for _ in range(COUNT)]
        case(n, elements, types)
    return out


FAKES = {"MSG_GetNetFieldList": lambda mu: LIST, "MSG_ReadDeltaField": lambda mu: None,
         "MSG_CopyFieldOver": lambda mu: None}
OBSERVE = {"MSG_GetNetFieldList": "ib", "MSG_ReadDeltaField": "xiqqqib", "MSG_CopyFieldOver": "qqqi"}

CASES = [{"name": "MSG_ReadDeltaHudElems", "ret": "void", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
