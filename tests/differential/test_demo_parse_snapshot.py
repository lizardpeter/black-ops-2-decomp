"""demo/demo_playback.cpp Demo_ParseSnapshot (Store MP 1405ED3D0, ZM 1405ED2E0).

The theater snapshot reader against the Store's own code, on both builds, with the exe's own MSG_ReadBit,
MSG_ReadBits, MSG_ReadByte, MSG_ReadShort, MSG_ReadLong and MSG_ReadData. The readers it hands the message to
(Demo_ReadMatchState, Demo_ReadPlayerStates, Demo_ReadPacketEntities, Demo_ReadPacketClients, Demo_ReadPacketActors,
GlassesClient_ParseSnapshot, Demo_ReadCustomSnapshotInformation) are faked and read nothing; they, the clip writers,
SV_SetServerStaticHeader, the key frame calls, Demo_SetupPlaybackForClient and Com_Error are observed. The client,
its snapshot ring, the connection and the playback (with its clip message) are test objects in OBJECTS, so the
playback's prevSnapshot copy, the clip writes and the commit into cl are compared; demo, svs, cls, svsHeader and
newSnap are the exe's own. Only well-formed files are used: complete messages and spawn debug buffers that fit
(records/bugs.tsv B0149 and B0165 are in tests/enhanced/test_demo_parse_snapshot.py).
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH
from test_msg_read_delta_entity import Writer

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
A = {
    "t6mp_msstore": dict(demo=0x1425A3280, clients=0x140E61BF8, max=0x140E5CA9C, clc=0x140E5CB18, glasses=0x1425A31B0,
                         cls=0x142CB7C80, svs=0x142FFD580, header=0x142121180, big_short=0x1441C4FA8,
                         big_long=0x1441C4FA0, short_no_swap=0x140471A70, long_no_swap=0x140471A80),
    "t6zm_msstore": dict(demo=0x1425A1300, clients=0x140E5FC78, max=0x140E5AB1C, clc=0x140E5AB98, glasses=0x1425A1230,
                         cls=0x142CB5D00, svs=0x142FFB600, header=0x14211F200, big_short=0x1441C3028,
                         big_long=0x1441C3020, short_no_swap=0x140472760, long_no_swap=0x140472770),
}
STATE = 0x88
IS_DEMO_CLIP = 0x200DC + 0xC
HAS_PROFILE = 0x200DC + 0xD
SNAP = 0x2AF80
SPAWN_POS = 0xA0674
PLAYBACK = 0xB0680
INITED = 0xB0688
PB = OBJECTS
CLIP_MSG = 0xEE828
CLIP_STATE = 0x1017A4
CLIP_SERVER_TIME = 0x1017AC
CL = OBJECTS + 0x102000
SNAPS = OBJECTS + 0x106000
SNAP_SIZE = 0x2A48
CLC = OBJECTS + 0x120000
CLIP_DATA = OBJECTS + 0x128000
DATA = SCRATCH + 0x50000
DATA_SIZE = 0x6000

rng = random.Random(0xB0149)


def msg_bytes(size, maxsize=DATA_SIZE):
    return struct.pack("<iiQQiiiiiiii", 0, 1, DATA, 0, maxsize, size, 0, 0, 0, 7, 0, 0)


def write_long(w, v):
    for i in range(4):
        w.byte((v >> (8 * i)) & 0xFF)


def write_short(w, v):
    w.byte(v & 0xFF)
    w.byte((v >> 8) & 0xFF)


def write_profile(w, r):
    """the extra network profile data: each section present or not, short lists"""
    for _ in range(2):
        on = r.randrange(2)
        w.bit_(on)
        if on:
            write_long(w, r.getrandbits(32))
            if _ == 0:
                write_long(w, r.getrandbits(32))
    for _ in range(r.randrange(3)):
        w.bit_(1)
        w.bits(r.getrandbits(5), 5)
        write_long(w, r.getrandbits(32))
    w.bit_(0)
    for _ in range(r.randrange(3)):
        w.bit_(1)
        w.bits(r.getrandbits(5), 5)
        write_short(w, r.getrandbits(16))
    w.bit_(0)
    for _ in range(r.randrange(3)):  # Demo_ParseClientPackets
        w.bit_(1)
        w.bits(r.getrandbits(5), 5)
        for _ in range(r.randrange(3)):
            w.bit_(1)
            write_long(w, r.getrandbits(32))
            w.bit_(r.randrange(2))
        w.bit_(0)
    w.bit_(0)
    for _ in range(r.randrange(3)):
        w.bit_(1)
        w.bits(r.getrandbits(5), 5)
        write_long(w, r.getrandbits(32))
        n = r.randrange(4)
        write_short(w, n)
        for _ in range(n):
            w.byte(r.getrandbits(8))
            write_short(w, r.getrandbits(16))
    w.bit_(0)


def message(r, profile, spawn, end_bit, custom):
    w = Writer()
    w.buf = bytearray(DATA_SIZE)
    write_long(w, r.randrange(1, 1 << 30))   # serverTime
    write_long(w, r.randrange(1, 1 << 30))   # physicsTime
    w.byte(r.choice([0, 0, 1, 3, 200]))      # delta
    w.byte(r.getrandbits(8))                 # snapFlags
    if profile:
        write_profile(w, r)
    if spawn is None:
        w.bit_(0)
    else:
        w.bit_(1)
        write_short(w, spawn)
        for _ in range(spawn):
            w.byte(r.getrandbits(8))
        w.bit_(end_bit)
    w.bit_(custom)
    return w.data()


def player_states(mu):
    out = mu.reg_read(x86.UC_X86_REG_RCX)
    time = mu.reg_read(x86.UC_X86_REG_R9) & 0xFFFFFFFF
    r = random.Random(time)
    mu.mem_write(out, bytes(r.getrandbits(8) for _ in range(0x2A08)))
    return out


def counter(k):
    return lambda mu: ((mu.reg_read(x86.UC_X86_REG_R8) & 0xFFFFFFFF) * k) % 23


FAKES = {
    "SV_SetServerStaticHeader": lambda mu: None,
    "Demo_ReadMatchState": lambda mu: None,
    "Demo_ReadPlayerStates": player_states,
    "Demo_ReadPacketEntities": counter(3),
    "Demo_ReadPacketClients": counter(5),
    "Demo_ReadPacketActors": counter(7),
    "GlassesClient_ParseSnapshot": lambda mu: None,
    "GlassCl_WriteDemoSnapshot": lambda mu: None,
    "Demo_ReadCustomSnapshotInformation": lambda mu: None,
    "Demo_WriteCustomSnapshotInformation": lambda mu: None,
    "Demo_ShouldGenerateKeyFrameSnapshot": lambda mu: (mu.reg_read(x86.UC_X86_REG_RDX) >> 3) & 1,
    "Demo_GenerateKeyFrameSnapshot": lambda mu: None,
    "Demo_SetupPlaybackForClient": lambda mu: None,
    "Com_Error": lambda mu: None,
}
# the glass calls' first argument and the key frame calls' unused ones are not passed by the Store
OBSERVE = {
    "SV_SetServerStaticHeader": "",
    "Demo_ReadMatchState": "iqi",
    "Demo_ReadPlayerStates": "xiqi",
    "Demo_ReadPacketEntities": "iqii",
    "Demo_ReadPacketClients": "iqii",
    "Demo_ReadPacketActors": "iqii",
    "GlassesClient_ParseSnapshot": "xiqb",
    "GlassCl_WriteDemoSnapshot": "xq",
    "Demo_ReadCustomSnapshotInformation": "iq",
    "Demo_WriteCustomSnapshotInformation": "iq",
    "Demo_ShouldGenerateKeyFrameSnapshot": "xi",
    "Demo_GenerateKeyFrameSnapshot": "ix",
    "Demo_SetupPlaybackForClient": "iq",
    "Com_Error": "is",
}


def setup_common(m, build, data, cfg):
    a = A[build]
    d = a["demo"]
    r = random.Random(cfg["seed"])
    m.write(DATA, data + bytes(0x10))
    m.write(a["big_short"], struct.pack("<Q", a["short_no_swap"]))
    m.write(a["big_long"], struct.pack("<Q", a["long_no_swap"]))
    m.u32(a["max"], 1)
    m.write(a["clients"], struct.pack("<Q", CL))
    m.write(a["clc"], struct.pack("<Q", CLC))
    m.u32(CLC + 0x4548, cfg["message_num"])
    m.u32(CLC + 0x454C, r.getrandbits(31))
    m.write(a["glasses"], struct.pack("<Q", OBJECTS + 0x1F0000 if cfg["glasses"] else 0))
    # cl: its snapshot ring and indexes
    m.write(CL + 0x48, struct.pack("<Qii", SNAPS, cfg["backup"], cfg["backup"] - 1))
    m.u32(CL + 0x68 + 0x10, cfg["old_message_num"])
    for off in (0x2BD4, 0x2BD8, 0x2BDC, 0x2BE0):
        m.u32(CL + off, r.randrange(1000))
    for i in range(cfg["backup"]):
        m.u32(SNAPS + i * SNAP_SIZE, 1)  # valid
        m.u32(SNAPS + i * SNAP_SIZE + 0x10, 100 + i)
    # the exe's demo, svs, cls, svsHeader
    m.u32(d + STATE, cfg["state"])
    m.write(d + IS_DEMO_CLIP, bytes([cfg["is_clip"], cfg["profile"]]))
    m.write(d + SNAP, bytes(r.getrandbits(8) for _ in range(0x40)))
    m.u32(d + SPAWN_POS, 77)
    m.write(a["cls"] + 0x188, struct.pack("<fff", r.uniform(-9e3, 9e3), r.uniform(-9e3, 9e3), r.uniform(-9e3, 9e3)))
    for off in (0x50, 0x74, 0x94, 0xB4, 0xF8, 0x100):
        m.u32(a["header"] + off, r.getrandbits(20))
    m.write(d + PLAYBACK, struct.pack("<Q", PB))
    m.write(d + INITED, bytes([cfg["inited"]]))
    m.u32(PB + CLIP_STATE, cfg["clip_state"])
    m.u32(PB + CLIP_SERVER_TIME, 5555)
    m.write(PB + 0x63580, bytes(r.getrandbits(8) for _ in range(0x20)))
    # the clip message: some already written, a part-filled byte, room or nearly full
    m.write(PB + CLIP_MSG, struct.pack("<iiQQiiiiiiii", 0, 0, CLIP_DATA, 0, cfg["clip_max"], 3, 0, 0,
                                       cfg["clip_bit"], 5, 0, 0))


def inputs(build):
    out = []

    def case(profile=False, spawn=None, end_bit=0, custom=0, **kw):
        seed = len(out)
        r = random.Random(seed * 7919 + 1)
        data = message(r, profile, spawn, end_bit, custom)
        backup = rng.choice([1, 4, 8])
        message_num = rng.randrange(10, 1000)
        cfg = dict(seed=seed, profile=int(profile), message_num=message_num, backup=backup,
                   old_message_num=message_num - rng.choice([1, 2, 3, backup, backup + 1, 40]),
                   glasses=rng.randrange(2), state=rng.choice([0, 2, 2]), is_clip=rng.randrange(2),
                   inited=rng.randrange(4) > 0, clip_state=rng.choice([0, 2, 2, 4]),
                   clip_max=rng.choice([0x400, 0x400, 4, 6, 9, 12, 14]), clip_bit=3 * 8 - rng.randrange(8))
        cfg.update(kw)

        def setup(m):
            setup_common(m, build, data, cfg)
        out.append({"args": [0, msg_bytes(len(data))], "setup": setup})

    case()
    case(state=2, inited=1, clip_state=4)  # previewing a clip: no prevSnapshot copy
    case(state=2, is_clip=1)               # playing a clip
    case(state=2, inited=1, clip_state=2, custom=1, profile=True, glasses=1, clip_max=0x400)
    for i in range(50):
        spawn = rng.choice([None, None, 0, 1, rng.randrange(64), 16384])
        case(profile=rng.randrange(2) == 1, spawn=spawn, end_bit=int(spawn is not None and i % 9 == 4),
             custom=rng.randrange(2))
    for i in range(16):  # recording a clip, often into a nearly full clip message
        case(profile=i % 2 == 0, spawn=rng.choice([None, 5]), custom=i % 3 == 0, state=2, inited=1, clip_state=2)
    case(state=2, inited=1, clip_state=2, clip_max=3)  # full before the first byte
    for i in range(32):  # the clip's bit writes from each bit position
        case(profile=i < 16, custom=(i // 8) % 2, state=2, inited=1, clip_state=2, clip_max=0x400, clip_bit=17 + i % 8)
    # the message ends inside the profile data's last byte list: the inlined MSG_ReadByte overflows, and the reads after
    # it come from what is left of the last bit byte (zeros) or fail
    for n in (1, 3):
        w = Writer()
        w.buf = bytearray(DATA_SIZE)
        for v in (1000, 2000):
            write_long(w, v)
        w.byte(0)
        w.byte(0)
        for _ in range(5):  # the first five sections absent
            w.bit_(0)
        w.bit_(1)
        w.bits(9, 5)
        write_long(w, 77)
        write_short(w, n + 2)
        for _ in range(n):
            w.byte(0x11)
            write_short(w, 0x2222)
        cut = w.readcount
        seed = len(out)
        cfg = dict(seed=seed, profile=1, message_num=50, backup=4, old_message_num=49, glasses=0, state=0, is_clip=0,
                   inited=0, clip_state=0, clip_max=0x400, clip_bit=24)
        data = w.data()[:cut]

        def setup(m, data=data, cfg=cfg):
            setup_common(m, build, data, cfg)
        out.append({"args": [0, msg_bytes(len(data))], "setup": setup})
    return out


CASES = [{"name": "Demo_ParseSnapshot", "ret": "void", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
