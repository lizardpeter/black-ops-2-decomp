"""demo/demo_playback.cpp Demo_Load (Store MP 1405DF380, ZM 1405DE9F0).

The film's block loader against the Store's own code, on both builds. The film in memory (s_demoFileBuffer's buffer)
and the previewed clip's buffer are test objects; Com_DecompressWithZLib and MSG_InitHuffman are faked and observed,
so the compressed block copied into demo.memBlock, the sizes, the read positions, demo.totalSize and demo.msg are
compared. Only well-formed films are used: blocks that fit in the file and in the 64 KB buffers (records/bugs.tsv
B0167 is in tests/enhanced/test_demo_load.py).
"""
import random
import struct

from unicorn import x86_const as x86

from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
A = {
    "t6mp_msstore": dict(demo=0x1425A3280, file=0x14438BBC0, msg_init=0x143FCE19C),
    "t6zm_msstore": dict(demo=0x1425A1300, file=0x144389C40, msg_init=0x143FCC21C),
}
TOTAL_SIZE = 0x200D4
MEM_BLOCK = 0xA0678
PLAYBACK = 0xB0680
INITED = 0xB0688
PB = OBJECTS - 0xEE000      # the playback: only its fields from mainClipRecordingBuf on are mapped
CLIP_STATE = 0x1017A4
MAIN_CLIP_BUF = 0xEE868
PREVIEW_INDEX = 0x243FC8
CLIP = OBJECTS + 0x160000   # the previewed clip's buffer
FILE = OBJECTS + 0x172000   # the film in memory

rng = random.Random(0xB0167)


def decompress(mu):
    # (from, inSize, to, outSize): the expanded size, made from the sizes
    n = mu.reg_read(x86.UC_X86_REG_RDX) & 0xFFFFFFFF
    out = mu.reg_read(x86.UC_X86_REG_R9) & 0xFFFFFFFF
    return (n * 3 + out) & 0xFFFF


FAKES = {"Com_DecompressWithZLib": decompress, "MSG_InitHuffman": lambda mu: None}
OBSERVE = {"Com_DecompressWithZLib": "qiqi", "MSG_InitHuffman": ""}


def block(r, size, zeros=0, expanded=None):
    data = bytes(r.getrandbits(8) for _ in range(size))
    return b"\0\0\0\0" * zeros + struct.pack("<ii", size, expanded if expanded is not None else r.randrange(0x10001)) + data


def setup_common(m, build, cfg):
    a = A[build]
    d = a["demo"]
    m.u32(a["msg_init"], cfg["msg_init"])
    m.u32(d + TOTAL_SIZE, cfg["total"])
    m.write(d + MEM_BLOCK + 8, bytes([0xAB]) * 64)  # cleared first
    m.write(d + 0x98, bytes(range(0x38)))           # demo.msg, set up again
    m.write(d + PLAYBACK, struct.pack("<Q", PB))
    m.write(d + INITED, bytes([cfg["inited"]]))
    m.u32(PB + CLIP_STATE, cfg["clip_state"])
    m.write(PB + MAIN_CLIP_BUF, struct.pack("<Q", CLIP))
    m.u32(PB + PREVIEW_INDEX, cfg["preview_at"])
    m.write(CLIP + cfg["preview_at"], cfg["clip"])
    m.write(a["file"], struct.pack("<Qii", FILE, len(cfg["file"]), cfg["file_at"]))
    m.write(FILE, cfg["file"])


def inputs(build):
    out = []

    def case(preview=False, size=None, zeros=0, expanded=None, inited=None, clip_state=None):
        r = random.Random(len(out) * 31 + 7)
        size = r.choice([1, 2, 17, 300, 4096]) if size is None else size
        lead = r.randrange(0, 64)
        data = block(r, size, zeros, expanded)
        if preview:
            cfg = dict(inited=1, clip_state=4, preview_at=lead * 4, clip=data, file=bytes(16), file_at=0)
        else:
            cfg = dict(inited=rng.randrange(2) if inited is None else inited,
                       clip_state=rng.choice([0, 2, 3]) if clip_state is None else clip_state,
                       preview_at=0, clip=bytes(8), file=bytes(lead) + data + bytes(r.randrange(8)), file_at=lead)
        cfg.update(msg_init=rng.randrange(2), total=rng.randrange(1 << 20))

        def setup(m, cfg=cfg):
            setup_common(m, build, cfg)
        out.append({"args": [], "setup": setup})

    for _ in range(12):
        case()
    for z in (1, 2, 5):
        case(zeros=z)
    case(size=0x10000, expanded=0x10000)
    case(inited=0, clip_state=4)  # previewing needs playbackInited
    for _ in range(6):
        case(preview=True)
    case(preview=True, size=0x10000)
    return out


CASES = [{"name": "Demo_Load", "ret": "void", "builds": BUILDS, "inputs": [],
          "by_build": {b: {"fakes": FAKES, "observe": OBSERVE, "inputs": inputs(b)} for b in BUILDS}}]
