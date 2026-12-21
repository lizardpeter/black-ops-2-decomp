"""demo/demo_playback.cpp Demo_ReadPacketActors (Store MP 1405ECB80, ZM 1405ECA90).

The theater actor reader against the Store's own code, on both builds, with the exe's own MSG_ReadBit, MSG_ReadBits,
MSG_ReadLong and MSG_GetNetFieldList. MSG_ReadDeltaActor is faked (it fills the new state from the actor number,
reports an actor removed when its number is 3 mod 4 and marks the message overflowed when it is 11 mod 23) and
observed, as are the clip writers. The client is a test clientActive_t in OBJECTS (parse-actor ring and its index);
demo is the exe's own, so demo.snapshot.actor, the counters and demo_defaultSnapInfo.fromBaseline are compared. The
clip-recording playback is placed as in test_demo_read_packet_entities.py. Only well-formed films are used (actor
numbers below 32); the others (records/bugs.tsv B0171) are in tests/enhanced/test_demo_read_packet_actors.py. The
inlined removal writer's branch for a missing old state (1405ECEEA) can't be reached: the reader always has one.
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH
from test_msg_read_delta_entity import Writer

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
A = {
    "t6mp_msstore": dict(demo=0x1425A3280, clients=0x140E61BF8, max=0x140E5CA9C, big_long=0x1441C4FA0,
                         long_no_swap=0x140471A80),
    "t6zm_msstore": dict(demo=0x1425A1300, clients=0x140E5FC78, max=0x140E5AB1C, big_long=0x1441C3020,
                         long_no_swap=0x140472770),
}
SNAP = 0x2AF80
ACTOR = SNAP + 0x709DC
PREV_NUM_ACTORS = SNAP + 0x7165C
PREV_NUM_PARSED = 0x9C608
CLIP_MSG = 0x9C674
CLIP_DATA = CLIP_MSG + 0x40
PLAYBACK = 0xB0680
INITED = 0xB0688
CLIP_MSG_IN_PLAYBACK = 0xEE828
CLIP_STATE_IN_PLAYBACK = 0x1017A4
AS = 0x64
DATA = SCRATCH + 0x50000
CL = OBJECTS
RING = OBJECTS + 0x10000
RING_SIZE = 40

rng = random.Random(0xB0171)


def encode(w, count, numbers):
    """the actor count (a long), then a 1 and MSG_ReadEntityIndex(msg, 5) per actor, then a 0"""
    for i in range(4):
        w.byte((count >> (8 * i)) & 0xFF)
    last = -1
    for n in numbers:
        w.bit_(1)
        if n == last + 1 and rng.randrange(2):
            w.bit_(1)
        else:
            w.bit_(0)
            w.bits(n, 5)
        last = n
    w.bit_(0)


def msg_bytes(size):
    return struct.pack("<iiQQiiiiiiii", 0, 1, DATA, 0, 0x2000, size, 0, 0, 0, 7, 0, 0)


def actor(number, seed):
    r = random.Random(seed)
    return struct.pack("<i", number) + bytes(r.getrandbits(8) for _ in range(AS - 4))


def read_delta(mu):
    number = struct.unpack("<i", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 0x28, 4)))[0]
    mu.mem_write(mu.reg_read(x86.UC_X86_REG_R9), struct.pack("<i", number) + bytes([(number * 5 + 3) & 0xFF]) * (AS - 4))
    if number % 23 == 11:
        mu.mem_write(mu.reg_read(x86.UC_X86_REG_RCX), struct.pack("<i", 1))
    return 1 if number % 4 == 3 else 0


FAKES = {"MSG_ReadDeltaActor": read_delta, "MSG_WriteDeltaActor": lambda mu: None,
         "MSG_WriteEntityRemoval": lambda mu: None}
# from is a pointer to the reader's own all-zero state when the old frame lacks the actor, so it is not compared
OBSERVE = {"MSG_ReadDeltaActor": "qixqi", "MSG_WriteDeltaActor": "qqixqi", "MSG_WriteEntityRemoval": "xqxib"}


def setup_common(m, build, data, cfg):
    a = A[build]
    d = a["demo"]
    m.write(DATA, data + bytes(0x10))
    m.write(a["big_long"], struct.pack("<Q", a["long_no_swap"]))
    m.u32(a["max"], 2)
    m.write(a["clients"], struct.pack("<Q", CL))
    m.write(CL + 0x30, struct.pack("<QI", RING, RING_SIZE))
    base = cfg["base"]
    m.u32(CL + 0x2BE0, base + len(cfg["old"]))
    m.u32(d + PREV_NUM_PARSED, base)
    for i, n in enumerate(cfg["old"]):
        m.write(RING + ((base + i) % RING_SIZE) * AS, actor(n, cfg["seed"] * 977 + i))
    for i in range(32):
        m.write(d + ACTOR + i * AS, actor(i, cfg["seed"] * 3 + i))
    playback = d + CLIP_MSG - CLIP_MSG_IN_PLAYBACK
    m.write(d + PLAYBACK, struct.pack("<Q", playback))
    m.write(d + INITED, bytes([cfg["inited"]]))
    m.u32(playback + CLIP_STATE_IN_PLAYBACK, cfg["clip_state"])
    m.write(d + CLIP_MSG, struct.pack("<iiQQiiiiiiii", 0, 0, d + CLIP_DATA, 0, cfg["clip_max"], 3, 0, 0,
                                      cfg["clip_bit"], 5, 0, 0))


def inputs(build):
    out = []

    def case(old, new, delta=True, cut=None, well_formed=True, **kw):
        w = Writer()
        w.buf = bytearray(0x400)
        encode(w, rng.randrange(-2, 40), new)
        data = w.data()
        if cut is not None:
            data = data[:cut]
        cfg = dict(seed=len(out), old=old, base=rng.randrange(500), inited=rng.randrange(2),
                   clip_state=rng.choice([0, 2, 2, 4]), clip_max=rng.choice([0x400, 0x400, 4, 6, 8, 9]),
                   clip_bit=24 - rng.randrange(8))
        cfg.update(kw)

        def setup(m, cfg=cfg, data=data):
            setup_common(m, build, data, cfg)
        out.append({"args": [rng.randrange(2), msg_bytes(len(data)), rng.randrange(1, 1 << 20),
                             rng.randrange(5) if delta else -1], "setup": setup, "well_formed": well_formed})

    case([], [])
    case([], [], delta=False)
    case([0, 1, 2], [])
    case([0, 4, 9], [1, 4, 9, 31])
    case([3, 5], [0, 1, 2, 3, 4, 5, 6, 7])
    for _ in range(40):
        old = sorted(rng.sample(range(32), rng.randrange(10)))
        new = sorted(rng.sample(range(32), rng.randrange(12)))
        case(old, new, delta=rng.randrange(5) > 0)
    for _ in range(14):  # recording, with actors that are removed (3, 7, 11) and room or not in the clip
        case(sorted(rng.sample(range(32), 4)), [3, 7, 11] + sorted(rng.sample([12, 13, 20, 26], 2)),
             inited=1, clip_state=2)
    case([1], [2], inited=1, clip_state=2, clip_max=3)  # the clip is full for the count and the closing 0
    case([0], [7], cut=2, well_formed=False)  # ends in the count (-1 actors) and the list (-1)
    return out


CASES = [{"name": "Demo_ReadPacketActors", "ret": "int", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
