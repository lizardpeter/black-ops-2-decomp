"""demo/demo_playback.cpp Demo_ReadPacketClients (Store MP 1405EC1F0, ZM 1405EC100).

The theater client reader against the Store's own code, on both builds, with the exe's own MSG_ReadBit, MSG_ReadBits,
MSG_GetNetFieldList, Demo_IsClipPreviewRunning and Dvar_GetInt. MSG_ReadDeltaClient is faked (it reads nothing,
reports a client removed when its number is 2 mod 5 and marks the message overflowed when it is 7 mod 29) and
observed, as are the clip writers, Demo_SwitchPlayerInternal (it answers from the client number),
Demo_SetupForPlayerSwitch and Dvar_SetIntFromSource. The client is a test clientActive_t in OBJECTS (parse-client ring
and its index), cgArray a test cg_t there too; demo is the exe's own, so demo.snapshot.client, the counters, the
player states the switch reads and the fog flag are compared. For the clip-recording cases the playback is placed so
its clipRecordingMsg and clipState fall in an unused stretch of demo, as in test_demo_read_packet_entities.py. Only
well-formed films are used (client numbers below 18); the others (records/bugs.tsv B0170) are in
tests/enhanced/test_demo_read_packet_clients.py.
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH
from test_msg_read_delta_entity import Writer

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
A = {
    "t6mp_msstore": dict(demo=0x1425A3280, clients=0x140E61BF8, max=0x140E5CA9C, demo_client=0x1425A3240,
                         cg=0x140E53A20),
    "t6zm_msstore": dict(demo=0x1425A1300, clients=0x140E5FC78, max=0x140E5AB1C, demo_client=0x1425A12C0,
                         cg=0x140E51AA0),
}
STATE = 0x88
IS_DEMO_CLIP = 0x200DC + 0xC
MAX_CLIENTS = 0x200DC + 4
SNAP = 0x2AF80
PS = SNAP + 0x100
PS_SIZE = 0x2A08
CLIENT = SNAP + 0x6F598
PREV_NUM_CLIENTS = SNAP + 0x709D8
PREV_NUM_PARSED = 0x9C604
CLIP_MSG = 0x9C674
CLIP_DATA = CLIP_MSG + 0x40
PLAYBACK = 0xB0680
INITED = 0xB0688
CLIP_MSG_IN_PLAYBACK = 0xEE828
CLIP_STATE_IN_PLAYBACK = 0x1017A4
CS = 0x120
DATA = SCRATCH + 0x50000
CL = OBJECTS
RING = OBJECTS + 0x10000
RING_SIZE = 24
CG = OBJECTS + 0x20000   # cg_t: only its fog flag (+0x6472C) is touched
DVAR = OBJECTS + 0x1F0000

rng = random.Random(0xB0170)


def encode(w, numbers):
    """the stream Demo_ReadPacketClients reads: a 1 and MSG_ReadEntityIndex(msg, 5) per client, then a 0"""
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


def client(number, seed):
    r = random.Random(seed)
    return struct.pack("<i", number) + bytes(r.getrandbits(8) for _ in range(CS - 4))


def read_delta(mu):
    number = struct.unpack("<i", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 0x28, 4)))[0]
    # the "read" state: its number and a pattern from it
    mu.mem_write(mu.reg_read(x86.UC_X86_REG_R9), struct.pack("<i", number) + bytes([(number * 7 + 1) & 0xFF]) * (CS - 4))
    if number % 29 == 7:
        mu.mem_write(mu.reg_read(x86.UC_X86_REG_RCX), struct.pack("<i", 1))
    return 1 if number % 5 == 2 else 0


FAKES = {
    "MSG_ReadDeltaClient": read_delta,
    "MSG_WriteDeltaClient": lambda mu: None,
    "MSG_WriteEntityRemoval": lambda mu: None,
    "Demo_SwitchPlayerInternal": lambda mu: 1 if (mu.reg_read(x86.UC_X86_REG_RCX) & 1) else 0,
    "Demo_SetupForPlayerSwitch": lambda mu: None,
    "Dvar_SetIntFromSource": lambda mu: None,
}
# the removal writer's first argument is not passed by the Store
OBSERVE = {
    "MSG_ReadDeltaClient": "qiqqi",
    "MSG_WriteDeltaClient": "qqiqqi",
    "MSG_WriteEntityRemoval": "xqxib",
    "Demo_SwitchPlayerInternal": "ibib",
    "Demo_SetupForPlayerSwitch": "i",
    "Dvar_SetIntFromSource": "qii",
}


def setup_common(m, build, data, cfg):
    a = A[build]
    d = a["demo"]
    r = random.Random(cfg["seed"])
    m.write(DATA, data + bytes(0x10))
    m.u32(a["max"], 2)
    m.write(a["clients"], struct.pack("<Q", CL))
    m.write(a["cg"], struct.pack("<Q", CG))
    kind = cfg.get("dvar", 6)  # demo_client as Dvar_GetInt reads it: missing, bool, float, int or string
    if kind is None:
        m.write(a["demo_client"], struct.pack("<Q", 0))
    else:
        m.write(a["demo_client"], struct.pack("<Q", DVAR))
        m.u32(DVAR + 0x18, kind)
        if kind == 1:
            m.write(DVAR + 0x20, bytes([cfg["followed"] != 0]))
        elif kind == 2:
            m.write(DVAR + 0x20, struct.pack("<f", cfg["followed"] + 0.25))
        elif kind == 8:
            m.write(DVAR + 0x20, struct.pack("<Q", DVAR + 0x100))
            m.write(DVAR + 0x100, b"%d\0" % cfg["followed"])
        else:
            m.u32(DVAR + 0x20, cfg["followed"] & 0xFFFFFFFF)
    m.write(CL + 0x20, struct.pack("<QI", RING, RING_SIZE))
    base = cfg["base"]
    m.u32(CL + 0x2BDC, base + len(cfg["old"]))
    m.u32(d + PREV_NUM_PARSED, base)
    for i, n in enumerate(cfg["old"]):
        m.write(RING + ((base + i) % RING_SIZE) * CS, client(n, cfg["seed"] * 977 + i))
    m.u32(d + MAX_CLIENTS, cfg["max_clients"])
    for i in range(18):  # the recorded clients and players the switch looks at
        m.write(d + CLIENT + i * CS, client(r.choice([-1, i, i]), cfg["seed"] * 3 + i))
        m.u32(d + PS + i * PS_SIZE, r.choice([0, 1000]))                 # commandTime
        m.u32(d + PS + i * PS_SIZE + 0x1A0, r.choice([i, i, i + 1]))     # clientNum
    if "leaving_as" in cfg:  # the leaving client 2 recorded as the followed one
        m.u32(d + CLIENT + 2 * CS, cfg["leaving_as"] & 0xFFFFFFFF)
    m.u32(d + STATE, 2 if cfg["playing"] else 0)
    m.write(d + IS_DEMO_CLIP, bytes([cfg["is_clip"]]))
    playback = d + CLIP_MSG - CLIP_MSG_IN_PLAYBACK
    m.write(d + PLAYBACK, struct.pack("<Q", playback))
    m.write(d + INITED, bytes([cfg["inited"]]))
    m.u32(playback + CLIP_STATE_IN_PLAYBACK, cfg["clip_state"])
    m.write(d + CLIP_MSG, struct.pack("<iiQQiiiiiiii", 0, 0, d + CLIP_DATA, 0, cfg["clip_max"], 3, 0, 0,
                                      cfg["clip_bit"], 5, 0, 0))


def inputs(build):
    out = []

    def case(old, new, delta=True, cut=None, lc=None, well_formed=True, **kw):
        w = Writer()
        w.buf = bytearray(0x400)
        w.bits(rng.randrange(32), 5)  # the count: only stored (and copied into the clip)
        encode(w, new)
        data = w.data()
        if cut is not None:
            data = data[:cut]
        cfg = dict(seed=len(out), old=old, base=rng.randrange(500), followed=rng.choice([-1, 0, 2, 7, 12]),
                   max_clients=rng.choice([0, 1, 8, 18]), playing=rng.randrange(2), is_clip=rng.randrange(4) == 0,
                   inited=rng.randrange(2), clip_state=rng.choice([0, 2, 2, 4]),
                   clip_max=rng.choice([0x400, 0x400, 4, 5, 9]), clip_bit=24 - rng.randrange(8))
        cfg.update(kw)

        def setup(m, cfg=cfg, data=data):
            setup_common(m, build, data, cfg)
        out.append({"args": [rng.randrange(2) if lc is None else lc, msg_bytes(len(data)), rng.randrange(1, 1 << 20),
                             rng.randrange(5) if delta else -1], "setup": setup, "well_formed": well_formed})

    case([], [])
    case([], [], delta=False)
    case([0, 1, 2], [], delta=True)
    case([0, 4, 9], [1, 4, 9, 17])
    case([3, 5], [0, 1, 2, 3, 4, 5, 6])
    for _ in range(40):
        old = sorted(rng.sample(range(18), rng.randrange(8)))
        new = sorted(rng.sample(range(18), rng.randrange(10)))
        case(old, new, delta=rng.randrange(5) > 0)
    for _ in range(12):  # recording, with clients that leave (2, 7, 12, 17) and room or not in the clip
        case(sorted(rng.sample(range(18), 4)), [2, 7, 12, 17] + sorted(rng.sample([0, 1, 3, 5], 2)),
             inited=1, clip_state=2)
    for f in (2, 7, 12, 17):  # the followed client leaves: switch or not
        for mc in (0, 3, 18):
            case([f], [f], followed=f, max_clients=mc, playing=0, inited=0)
    case([0], [7], cut=1, well_formed=False)  # ends early: the number read is -1 (B0170)
    for kind, seen in ((None, 0), (1, 1), (2, 2), (7, 2), (8, 2)):
        case([2], [2], followed=2, max_clients=6, playing=0, inited=0, dvar=kind, lc=0, leaving_as=seen)
    case([2], [2], followed=-3, max_clients=6, playing=0, inited=0, lc=0, leaving_as=-3)   # a followed number below -1
    case([1], [3], inited=1, clip_state=2, clip_max=3)                   # the clip is full for the closing 0
    return out


CASES = [{"name": "Demo_ReadPacketClients", "ret": "int", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
