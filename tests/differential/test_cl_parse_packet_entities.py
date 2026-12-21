"""client_mp/cl_parse_mp.cpp CL_ParsePacketEntities (Store MP 1401BB1D0, ZM 1401BC620).

The snapshot entity merger against the Store's own code, on both builds, with the exe's own MSG_ReadBit, MSG_ReadBits,
CL_CopyOldEntity and CL_DeltaEntity. MSG_ReadDeltaEntity is faked (it reads nothing; it reports an entity removed
when its number is 3 mod 7 and marks the message overflowed when it is 6 mod 61) and observed: which number, into which state. The client is a test clientActive_t in
OBJECTS (only its parse-entity ring and index are read) and cls is the exe's own, so writes to cls.noDeltaEntities
are compared. Old frames come from the ring or, with snapFlags 0x10, from cls.noDeltaEntities; new frames go to either.
Messages are entity numbers in all three encodings (+1, +4 bits, full 10 bits), ending with 0x3FF. The end-of-message Com_Error is not run. Only well-formed
messages are used (numbers below 0x3FF, at most 1024 entities into cls.noDeltaEntities); the others
(records/bugs.tsv B0164) are in tests/enhanced/test_cl_parse_packet_entities.py.
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH
from test_msg_read_delta_entity import Writer

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
CLS = {"t6mp_msstore": 0x142CB7C80, "t6zm_msstore": 0x142CB5D00}
NEXT_NO_DELTA = 0xB810
NO_DELTA = 0xB814
ENT = 0xF8
FRAME = 0x2A48
DATA = SCRATCH + 0x50000
CL = OBJECTS + 0x10000
RING = OBJECTS + 0x20000
RING_SIZE = 48

rng = random.Random(0xB0164)


def encode_numbers(numbers):
    """the entity numbers as MSG_ReadEntityIndex(msg, 10) reads them, from lastEntityRef -1, then 0x3FF"""
    w = Writer()
    last = -1
    for n in list(numbers) + [0x3FF]:
        d = n - last
        if d == 1 and rng.randrange(3):
            w.bit_(1)
        elif 0 <= d < 16 and rng.randrange(2):
            w.bit_(0)
            w.bit_(0)
            w.bits(d, 4)
        else:
            w.bit_(0)
            w.bit_(1)
            w.bits(n, 10)
        last = n
    return w.data()


def msg_bytes(size):
    # lastEntityRef -1, as the snapshot parser sets it
    return struct.pack("<iiQQiiiiiiii", 0, 1, DATA, 0, 0x800, size, 0, 0, 0, -1, 0, 0)


def frame(snap_flags, num_entities, parse_index):
    out = bytearray(FRAME)
    out[4:8] = struct.pack("<i", snap_flags)
    out[0x2A28:0x2A2C] = struct.pack("<i", num_entities)
    out[0x2A38:0x2A3C] = struct.pack("<i", parse_index)
    return bytes(out)


def entity(number, seed):
    r = random.Random(seed)
    return struct.pack("<i", number) + bytes(r.getrandbits(8) for _ in range(ENT - 4))


def read_delta(mu):
    number = struct.unpack("<i", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 0x28, 4)))[0]
    if number % 61 == 6:  # a corrupt entity: the reader marks the message overflowed, which ends the loop
        mu.mem_write(mu.reg_read(x86.UC_X86_REG_RCX), struct.pack("<i", 1))
    return 1 if number % 7 == 3 else 0


def inputs(build):
    out = []

    def case(old_numbers, old_no_delta, new_numbers, new_no_delta, parse_index, next_no_delta=0, old=True):
        data = encode_numbers(new_numbers)
        old_index = rng.randrange(RING_SIZE)
        seed = len(out)

        def setup(m):
            m.write(CL + 0x10, struct.pack("<QI", RING, RING_SIZE))
            m.u32(CL + 0x2BD8, parse_index)
            m.write(DATA, data + bytes(0x10))
            m.u32(CLS[build] + NEXT_NO_DELTA, next_no_delta)
            for i, n in enumerate(old_numbers):
                if old_no_delta:
                    m.write(CLS[build] + NO_DELTA + i * ENT, entity(n, seed * 1000 + i))
                else:
                    m.write(RING + ((old_index + i) % RING_SIZE) * ENT, entity(n, seed * 1000 + i))
        oldframe = frame(0x10 if old_no_delta else 0, len(old_numbers), old_index) if old else 0
        out.append({"args": [CL, msg_bytes(len(data)), 4321, oldframe, frame(0x10 if new_no_delta else 0, 0, 0)],
                    "setup": setup})

    case([], False, [], False, 0, old=False)
    case([], False, [0, 1, 2, 5, 100, 1022], False, 7, old=False)
    case([], False, [3, 4, 10], True, 0, old=False)
    for _ in range(40):
        old = sorted(rng.sample(range(0x3FF), rng.randint(0, 30)))
        new = sorted(rng.sample(range(0x3FF), rng.randint(0, 30)))
        if old and rng.randrange(2):  # share some numbers: deltas from the old frame
            new = sorted(set(new) | set(rng.sample(old, min(len(old), 8))))
        case(old, rng.randrange(3) == 0, new, rng.randrange(3) == 0, rng.randrange(1000), rng.randrange(5))
    case([], False, list(range(1000)), True, 0, old=False)   # a full no-delta frame (1000 of the 1024 entries)
    return out


FAKES = {"MSG_ReadDeltaEntity": read_delta}
OBSERVE = {"MSG_ReadDeltaEntity": "xixqi"}

CASES = [{"name": "CL_ParsePacketEntities", "ret": "int", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
