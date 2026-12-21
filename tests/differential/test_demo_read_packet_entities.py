"""demo/demo_playback.cpp Demo_ReadPacketEntities (Store MP 1405EB2A0, ZM 1405EB1B0).

The theater entity reader against the Store's own code, on both builds, with the exe's own MSG_ReadBit and
MSG_ReadBits. MSG_ReadDeltaEntity is faked (it reads nothing, reports an entity removed when its number is 3 mod 7
and marks the message overflowed when it is 6 mod 61) and observed, as are MSG_WriteEntity, MSG_WriteEntityIndex and
Demo_AdjustTimeForEntityState. The client is a test clientActive_t in OBJECTS (parse-entity ring, its index and the
entity baselines); demo is the exe's own, so demo.snapshot.ent, entClientMask and the counters are compared. For the
clip-recording cases the playback is placed so that its clipRecordingMsg and clipState fall in an unused stretch of
demo (the spawn debug buffer and memBlock), so the inlined clip bit writes are compared too. Only well-formed files
are used (entity numbers below 0x3FF); the others (records/bugs.tsv B0150) are in
tests/enhanced/test_demo_read_packet_entities.py.
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH
from test_msg_read_delta_entity import Writer

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
A = {
    "t6mp_msstore": dict(demo=0x1425A3280, clients=0x140E61BF8, max=0x140E5CA9C, demo_client=0x1425A3240),
    "t6zm_msstore": dict(demo=0x1425A1300, clients=0x140E5FC78, max=0x140E5AB1C, demo_client=0x1425A12C0),
}
STATE = 0x88
IS_DEMO_CLIP = 0x200DC + 0xC
SNAP = 0x2AF80
ENT = SNAP + 0x2F590
MASK = SNAP + 0x6D590
PREV_NUM_ENTITIES = SNAP + 0x6F590
PREV_NUM_PARSED = 0x9C600
CLIP_MSG = 0x9C674          # the spawn debug buffer: where the test's clipRecordingMsg goes
CLIP_DATA = CLIP_MSG + 0x40
PLAYBACK = 0xB0680
INITED = 0xB0688
CLIP_MSG_IN_PLAYBACK = 0xEE828
CLIP_STATE_IN_PLAYBACK = 0x1017A4
CLIP_SERVER_TIME_IN_PLAYBACK = 0x1017AC
ES = 0xF8
DATA = SCRATCH + 0x50000
CL = OBJECTS
RING = OBJECTS + 0x100000
RING_SIZE = 64
DVAR = OBJECTS + 0x1F0000  # a test demo_client: int, or string (read with atoi)

rng = random.Random(0xB0150)


def encode_numbers(w, entries):
    """entries: (number, mask or None); the stream MSG_ReadEntityIndex(msg, 10) reads, then 0x3FF"""
    last = -1
    for n, mask in list(entries) + [(0x3FF, None)]:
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
        if n == 0x3FF:
            break
        if mask is None:
            w.bit_(0)
        else:
            w.bit_(1)
            w.bits(mask, 18)


def msg_bytes(size):
    return struct.pack("<iiQQiiiiiiii", 0, 1, DATA, 0, 0x2000, size, 0, 0, 0, 7, 0, 0)


def entity(number, seed):
    r = random.Random(seed)
    return struct.pack("<i", number) + bytes(r.getrandbits(8) for _ in range(ES - 4))


def read_delta(mu):
    number = struct.unpack("<i", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 0x28, 4)))[0]
    if number % 61 == 6:
        mu.mem_write(mu.reg_read(x86.UC_X86_REG_RCX), struct.pack("<i", 1))
    return 1 if number % 7 == 3 else 0


def setup_common(m, build, data, old, base, record, playing_clip, seed, clip_max=0x2000, clip_bit=24, dvar=None):
    a = A[build]
    d = a["demo"]
    m.write(DATA, data + bytes(0x10))
    m.u32(a["max"], 1)
    m.write(a["clients"], struct.pack("<Q", CL))
    if dvar is None:
        m.write(a["demo_client"], struct.pack("<Q", 0))
    else:
        m.write(a["demo_client"], struct.pack("<Q", DVAR))
        m.u32(DVAR + 0x18, dvar)
        m.write(DVAR + 0x20, struct.pack("<Q", 2 if dvar == 6 else DVAR + 0x100))
        m.write(DVAR + 0x100, b"3\0")
    m.write(CL + 0x10, struct.pack("<QI", RING, RING_SIZE))
    m.u32(CL + 0x2BD8, base + len(old))
    m.u32(d + PREV_NUM_PARSED, base)
    for i, n in enumerate(old):
        m.write(RING + ((base + i) % RING_SIZE) * ES, entity(n, seed * 977 + i))
    for n in range(0, 0x3FF, 37):  # some baselines and recorded states
        m.write(CL + 0x4C2CC + n * ES, entity(n, seed + n))
        m.write(d + ENT + n * ES, entity(n, seed * 3 + n))
    m.u32(d + STATE, 2 if playing_clip else 0)
    m.write(d + IS_DEMO_CLIP, bytes([1 if playing_clip else 0]))
    if record or playing_clip:
        playback = d + CLIP_MSG - CLIP_MSG_IN_PLAYBACK
        m.write(d + PLAYBACK, struct.pack("<Q", playback))
        m.write(d + INITED, bytes([1]))
        m.u32(playback + CLIP_STATE_IN_PLAYBACK, 2 if record else 0)
        m.u32(playback + CLIP_SERVER_TIME_IN_PLAYBACK, 5555)
        # the clip message: data in the rest of the buffer, some already written, a part-filled byte
        m.write(d + CLIP_MSG, struct.pack("<iiQQiiiiiiii", 0, 0, d + CLIP_DATA, 0, clip_max, 3, 0, 0, clip_bit, 5, 0, 0))
    else:
        m.write(d + INITED, bytes([0]))


def inputs(build):
    out = []

    def case(old, new, delta=True, base=None, record=False, playing_clip=False, cut=None, count=None):
        w = Writer()
        w.buf = bytearray(0x2000)
        w.bits(len(new) if count is None else count, 11)  # only stored (and copied into the clip)
        encode_numbers(w, new)
        data = w.data()
        if cut is not None:
            data = data[:cut(len(data))]
        base = rng.randrange(1000) if base is None else base
        seed = len(out)
        clip_max = rng.choice([0x2000, 0x2000, 5, 9, 30])  # the clip message: room, or nearly full
        dvar = rng.choice([None, 6, 8])
        clip_bit = 3 * 8 - rng.randrange(0, 8)          # a part-filled last byte

        def setup(m):
            setup_common(m, build, data, old, base, record, playing_clip, seed, clip_max, clip_bit, dvar)
        out.append({"args": [0, msg_bytes(len(data)), 2222, 0 if delta else -1], "setup": setup})

    case([], [])
    case([], [(0, None), (1, 5), (2, None)], delta=False)
    for i in range(40):
        old = sorted(rng.sample(range(0x3FF), rng.randint(0, 20)))
        new_numbers = sorted(rng.sample(range(0x3FF), rng.randint(0, 20)))
        if old and rng.randrange(2):
            new_numbers = sorted(set(new_numbers) | set(rng.sample(old, min(len(old), 6))))
        new = [(n, rng.getrandbits(18) if rng.randrange(2) else None) for n in new_numbers]
        case(old, new, delta=rng.randrange(5) > 0, record=i % 3 == 0, playing_clip=i % 5 == 1)
    for i in range(24):  # recording, often into a nearly full clip message
        old = sorted(rng.sample(range(0x3FF), 6))
        new = [(n, rng.getrandbits(18)) for n in sorted(rng.sample(range(0x3FF), 8))]
        case(old, new, record=True, count=rng.getrandbits(11))
    # the old frame's entities past the last named one, with a 9999 end marker in the ring
    case([5, 9, 9999, 40], [(2, 1)], base=10)
    return out


FAKES = {"MSG_ReadDeltaEntity": read_delta, "MSG_WriteEntity": lambda mu: 0, "MSG_WriteEntityIndex": lambda mu: None,
         "Demo_AdjustTimeForEntityState": lambda mu: None}
# MSG_WriteEntityIndex's first argument is not passed by the Store (it does not use it)
OBSERVE = {"MSG_ReadDeltaEntity": "xiqqi", "MSG_WriteEntity": "xqiiiqqi", "MSG_WriteEntityIndex": "xqii",
           "Demo_AdjustTimeForEntityState": "iiq"}

CASES = [{"name": "Demo_ReadPacketEntities", "ret": "int", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
