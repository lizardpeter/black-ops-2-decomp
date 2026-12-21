"""demo/demo_playback.cpp Demo_ReadFooter (Store MP 1405EE2A0, ZM 1405EE1B0).

The film's footer reader against the Store's own code, on both builds, with the exe's own MSG_ReadBit, MSG_ReadByte,
MSG_ReadShort, MSG_ReadLong, MSG_ReadInt64 and MSG_ReadString. The film in memory is a test object; the decompressor
is faked as a copy (the footer's message is the block's bytes), and va and Com_Error are faked and observed, so the
footer, the memory block, msgBuf1, the read position and the helicopter patches are compared. Only well-formed films
are used: a footer inside the film, a block that fits the 64 KB buffers and counts within their arrays
(records/bugs.tsv B0168 is in tests/enhanced/test_demo_read_footer.py). The inlined reads' split-data branches can't
be reached: the footer's message has no split data.
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS, SCRATCH
from test_msg_read_delta_entity import Writer

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
A = {
    "t6mp_msstore": dict(demo=0x1425A3280, file=0x14438BBC0, msg_init=0x143FCE19C, big_short=0x1441C4FA8,
                         big_long=0x1441C4FA0, big_long64=0x1441B2F38, short_no_swap=0x140471A70,
                         long_no_swap=0x140471A80, long64_no_swap=0x1400DEAB0),
    # ZM's no-swap 64-bit function isn't identified: any `mov rax, rcx; ret` does (1400E0AA0)
    "t6zm_msstore": dict(demo=0x1425A1300, file=0x144389C40, msg_init=0x143FCC21C, big_short=0x1441C3028,
                         big_long=0x1441C3020, big_long64=0x1441B0FB8, short_no_swap=0x140472760,
                         long_no_swap=0x140472770, long64_no_swap=0x1400E0AA0),
}
VERSION = 0x200DC
FILE = OBJECTS + 0x100000
VA_OUT = SCRATCH + 0x70000  # va's answer (unused)

rng = random.Random(0xB0168)


def copy_block(mu):
    # (from, inSize, to, outSize): the "expanded" message is the block's bytes, as many as fit the room
    src = mu.reg_read(x86.UC_X86_REG_RCX)
    n = mu.reg_read(x86.UC_X86_REG_RDX) & 0xFFFFFFFF
    dst = mu.reg_read(x86.UC_X86_REG_R8)
    n = min(n, mu.reg_read(x86.UC_X86_REG_R9) & 0xFFFFFFFF)
    if n:
        mu.mem_write(dst, bytes(mu.mem_read(src, n)))
    return n


FAKES = {"Com_DecompressWithZLib": copy_block, "MSG_InitHuffman": lambda mu: None, "Com_Error": lambda mu: None,
         "va": lambda mu: VA_OUT}
OBSERVE = {"Com_DecompressWithZLib": "qiqi", "MSG_InitHuffman": "", "Com_Error": "is", "va": "ss"}


class Footer:
    """The footer's message, written as Demo_ReadFooter reads it."""

    def __init__(self):
        self.w = Writer()
        self.w.buf = bytearray(0x10000)

    def long(self, v):
        for i in range(4):
            self.w.byte((v >> (8 * i)) & 0xFF)

    def short(self, v):
        self.w.byte(v & 0xFF)
        self.w.byte((v >> 8) & 0xFF)

    def int64(self, v):
        for i in range(8):
            self.w.byte((v >> (8 * i)) & 0xFF)

    def string(self, s):
        for c in s:
            self.w.byte(c)
        self.w.byte(0)

    def data(self):
        return self.w.data()


def footer_message(r, version, counts=None, truncate=None, short=False):
    f = Footer()
    tagged, players, bookmarks, patches = counts or (r.randrange(31), r.randrange(51), r.randrange(40), r.randrange(33))
    f.long(version)
    f.long(r.getrandbits(31))
    f.long(r.getrandbits(31))
    f.long(tagged)
    for _ in range(tagged):
        f.long(r.getrandbits(32))
    for limit in (0x100, 0x100, 0x100, 0x100, 0x20, 0x16, 0x40):
        n = r.choice([0, 1, 2]) if short else r.choice([0, 3, limit - 1, limit + 5])
        text = bytes(r.choice(b"abcdef_ \x92") for _ in range(n))
        f.string(text)
        if limit == 0x16:
            f.w.bit_(r.randrange(2))
    f.w.bit_(r.randrange(2))
    f.long(r.getrandbits(32))
    f.long(players)
    for _ in range(players):
        f.w.byte(r.getrandbits(8))
        f.w.byte(r.getrandbits(8))
        f.int64(r.getrandbits(64))
        f.long(r.getrandbits(32))
        f.long(r.getrandbits(32))
        f.w.byte(r.getrandbits(8))
        f.w.byte(r.getrandbits(8))
    f.long(bookmarks)
    for _ in range(bookmarks):
        f.w.byte(r.getrandbits(8))
        f.long(r.getrandbits(32))
        f.w.byte(r.getrandbits(8))
        f.w.byte(r.getrandbits(8))
        f.long(r.getrandbits(32))
        f.short(r.getrandbits(16))
        f.w.byte(r.getrandbits(8))
        f.long(r.getrandbits(32))
        f.w.bit_(r.randrange(2))
        f.w.byte(r.getrandbits(8))
    f.long(patches)
    for _ in range(patches):
        f.long(r.getrandbits(32))
        for _ in range(3):
            f.long(struct.unpack("<I", struct.pack("<f", r.uniform(-4000, 4000)))[0])
        f.short(r.getrandbits(16))
        f.w.bit_(r.randrange(2))
    data = f.data()
    return data if truncate is None else data[:truncate]


def film(r, header_version, footer_version, end_version, message, extra=None):
    """the film in memory: some blocks, then the footer's block and its size and version"""
    lead = bytes(r.getrandbits(8) for _ in range(r.randrange(64)))
    block = struct.pack("<ii", len(message), len(message)) + message
    size = len(block) if extra is None else extra
    return lead + block + struct.pack("<ii", size, end_version)


def setup_common(m, build, cfg):
    a = A[build]
    d = a["demo"]
    m.write(a["big_short"], struct.pack("<Q", a["short_no_swap"]))
    m.write(a["big_long"], struct.pack("<Q", a["long_no_swap"]))
    m.write(a["big_long64"], struct.pack("<Q", a["long64_no_swap"]))
    m.u32(a["msg_init"], cfg.get("msg_init", 1))
    m.u32(d + VERSION, cfg["header_version"])
    m.u32(d + VERSION + 4, cfg.get("max_clients", 12))                     # the header's player count
    m.u32(d + VERSION + 8, cfg.get("default_client", -1) & 0xFFFFFFFF)    # and default client
    m.write(a["file"], struct.pack("<Qii", FILE, len(cfg["film"]), cfg["read_pos"]))
    m.write(FILE, cfg["film"])


def inputs(build):
    out = []

    def case(handle=None, header_version=None, footer_version=None, end_version=None, counts=None, truncate=None):
        r = random.Random(len(out) * 131 + 3)
        hv = r.choice([1, 17, 0x7F]) if header_version is None else header_version
        fv = hv if footer_version is None else footer_version
        ev = hv if end_version is None else end_version
        msg = footer_message(r, fv, counts, truncate)
        mc = r.choice([1, 8, 18])
        cfg = dict(header_version=hv, film=film(r, hv, fv, ev, msg), read_pos=r.randrange(1 << 16), max_clients=mc,
                   default_client=r.choice([-1, 0, mc - 1]))
        h = rng.choice([0, 0, 1, 77]) if handle is None else handle

        def setup(m, cfg=cfg):
            setup_common(m, build, cfg)
        out.append({"args": [b"films/match_7\0", h], "setup": setup})

    for _ in range(16):
        case()
    case(counts=(0, 0, 0, 0))
    case(counts=(30, 50, 2500, 32))  # every array full
    for h in (0, 5):
        case(handle=h, end_version=99)      # the version at the end differs
        case(handle=h, footer_version=98)   # the footer's own version differs
    for t in (3, 20, 600):
        case(truncate=t)  # the footer's message ends early: reads give -1 (counts of -1 read nothing)
    # ends inside every kind of field, cut at each byte of the message (seven bookmarks and eight patches so the
    # last of each needs a new byte for its bit)
    full = len(footer_message(random.Random(5), 1, (1, 1, 7, 8), short=True))
    for t in range(full):
        r = random.Random(5)
        msg = footer_message(r, 1, (1, 1, 7, 8), t, short=True)
        cfg = dict(header_version=1, film=film(random.Random(t), 1, 1, 1, msg), read_pos=0, msg_init=t % 2)

        def setup(m, cfg=cfg):
            setup_common(m, build, cfg)
        out.append({"args": [b"films/match_7\0", 0], "setup": setup})
    return out


CASES = [{"name": "Demo_ReadFooter", "ret": "bool", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
