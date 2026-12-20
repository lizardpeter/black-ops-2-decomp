"""qcommon/msg.cpp MSG_ReadDeltaFields (Store MP 1403AE030, ZM 1403AE370).

The match/client/actor/player-state delta reader against the Store's own code, on both builds, with the exe's own
MSG_ReadBit, MSG_ReadBits and MSG_ReadNumFieldsSkipped. MSG_ReadDeltaField and MSG_CopyFieldOver are faked and
observed (which field each is given, in order). The messages come from a writer that mirrors the reader's cursors
(test_msg_read_delta_entity.Writer) and encodes the last-changed index and the skips the way the readers decode them,
for both skip encodings (skippedFieldBits 1: unary; above 1: an escape bit, then groups of bits). Only well-formed
messages are used: a last-changed index below numFields that the skips land on exactly. The out-of-range forms
(records/bugs.tsv B0161) are exercised in tests/enhanced/test_msg_read_delta_fields.py.
"""
import random
import struct

from harness import OBJECTS, SCRATCH
from test_msg_read_delta_entity import Writer, NETFIELD_SIZE

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
DATA = SCRATCH + 0x50000
FIELDS = OBJECTS + 0x60000

rng = random.Random(0xB0161)


def write_skip(w, skip, skipped_bits):
    # inverse of MSG_ReadNumFieldsSkipped 1403ADEC0
    if skipped_bits == 1:
        for _ in range(skip - 1):
            w.bit_(0)
        w.bit_(1)
        return
    if skip == 1 and rng.randrange(2):
        w.bit_(1)
        return
    w.bit_(0)
    escape = (1 << skipped_bits) - 1
    rest = skip - 1
    while rest >= escape:
        w.bits(escape, skipped_bits)
        rest -= escape
    w.bits(rest, skipped_bits)


def last_changed_bits(num_fields):
    return num_fields.bit_length()


def message(num_fields, changed, skipped_bits):
    """changed: sorted field indices (the last is lastChanged), or None for no change at all."""
    w = Writer()
    if changed is None:
        w.bit_(0)
        return w.data()
    w.bit_(1)
    w.bit_(rng.randrange(2))  # ignored
    last = changed[-1] if changed else -1
    w.bits(last & ((1 << last_changed_bits(num_fields)) - 1), last_changed_bits(num_fields))
    prev = -1
    for c in changed:
        write_skip(w, c - prev, skipped_bits)
        prev = c
    return w.data()


def msg_bytes(size):
    return struct.pack("<iiQQiiiiiiii", 0, 1, DATA, 0, 0x400, size, 0, 0, 0, 7, 0, 0)


def fields_bytes(n, seed):
    r = random.Random(seed)
    return b"".join(struct.pack("<QQiI", 0, 0, r.choice([0, 8, 32]), r.choice([0, 0, 0, 2, 1]))
                    for _ in range(n + 4))


def inputs(build):
    out = []

    # well_formed: what a host's writer sends (lastChanged a field index); the others the enhanced build rejects
    def case(num_fields, changed, skipped_bits, seed, data=None, well_formed=True):
        data = message(num_fields, changed, skipped_bits) if data is None else data
        table = fields_bytes(num_fields, seed)

        def setup(w):
            w.write(DATA, data + bytes(0x10))
            w.write(FIELDS, table)
        out.append({"args": [msg_bytes(len(data)), 500, bytes(0x40), bytes(0x40), num_fields, FIELDS, skipped_bits],
                    "setup": setup, "well_formed": well_formed})

    case(10, None, 1, 1)                        # nothing changed: every field copied
    case(0, None, 1, 2)
    case(10, [], 1, 3, well_formed=False)  # lastChanged 15 (-1 in 4 bits) > numFields: overflowed
    case(1, [0], 1, 4)
    case(0, [0], 1, 6, well_formed=False)  # no fields: lastChanged is read in 0 bits
    case(1, [0], 5, 5)
    for i in range(50):
        n = rng.choice([2, 3, 7, 8, 9, 16, 33, 64, 100, 255])
        bits = rng.choice([1, 1, 2, 3, 5])
        k = rng.randint(1, min(n, 14))
        changed = sorted(rng.sample(range(n), k))
        if rng.randrange(4) == 0:
            changed[-1] = n - 1  # the last field
        changed = sorted(set(changed))
        case(n, changed, bits, 10 + i)
    return out


FAKES = {"MSG_ReadDeltaField": lambda mu: None, "MSG_CopyFieldOver": lambda mu: None}
OBSERVE = {"MSG_ReadDeltaField": "xixxqib", "MSG_CopyFieldOver": "qxxi"}

CASES = [{"name": "MSG_ReadDeltaFields", "ret": "void", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
