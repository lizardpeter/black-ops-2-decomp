"""cgame/cg_draw_debug.cpp: CG_DrawChangelistMismatch (server 00430A40; the Store inlines it into CL_DrawScreen).

Every callee is faked: whether connect paths are being made, the font (registered on first use), the corner print
scale, the text width, the corner offset dvar, each party's verdict, the changelist and va, and the corner print,
which is observed with every argument and returns the next line's y.
"""
import random
import struct

from harness import OBJECTS
from unicorn import x86_const as x86

SERVER = ["CoDMPServer_PC"]
SMALL_DEV_FONT = 0x011AC9F8  # cgMedia.smallDevFont
FONT = 0x00C00000            # a font pointer (never read)
TEXT = OBJECTS + 0x1000      # va's buffer
S = {}


def arg(mu, i):
    return struct.unpack("<I", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_ESP) + 4 + 4 * i, 4)))[0]


def signed(v):
    return v - (1 << 32) if v & 0x80000000 else v


def va(mu):
    text = "c: %i s: %i" % (signed(arg(mu, 1)), signed(arg(mu, 2)))
    mu.mem_write(TEXT, text.encode() + b"\0")
    return TEXT


def vec2(mu):
    mu.mem_write(arg(mu, 1), struct.pack("<ff", *S["offset"]))


def verdict(mu):
    return S["verdicts"].pop(0)


def setup(exit_paths, font, registered, scale, width, offset, verdicts, prints):
    def run(w):
        w.u32(SMALL_DEV_FONT, font)
        S.update(exit=exit_paths, registered=registered, scale=scale, width=width, offset=offset,
                 verdicts=list(verdicts), prints=list(prints))
    return run


def inputs(seed):
    r = random.Random(seed)
    out = []
    for _ in range(160):
        out.append({"args": [r.choice((0, 1, 3))], "setup": setup(
            r.random() < 0.15, r.choice((0, FONT, FONT)), r.choice((0, FONT + 0x40, FONT + 0x40)),
            r.choice((0.5, 1.0, 1.25, 0.333)), r.choice((0, 64, 77, 200)),
            (r.choice((0.0, -12.5, 40.0)), r.choice((0.0, 3.0))), [r.random() < 0.5, r.random() < 0.5],
            [r.choice((10.0, 24.5, 0.0)), r.choice((40.0, 1.5))])})
    return out


FAKES = {
    "G_ExitAfterConnectPaths": lambda mu: S["exit"],
    "CL_RegisterFont": lambda mu: S["registered"],
    "CG_GetCornerDebugPrintScale_X": lambda mu: S["scale"],
    "R_TextWidth": lambda mu: S["width"],
    "Dvar_GetVec2": vec2,
    "Party_ShouldDisplayChangelistWarning": verdict,
    "Com_GetChangelist": lambda mu: 1511408,
    "va": va,
    "CG_CornerDebugPrint": lambda mu: S["prints"].pop(0),
}
SEEN = {"G_ExitAfterConnectPaths": "", "CL_RegisterFont": "si", "CG_GetCornerDebugPrintScale_X": "",
        "R_TextWidth": "isiq", "Dvar_GetVec2": "qx", "Party_ShouldDisplayChangelistWarning": "q",
        "Com_GetChangelist": "", "va": "sii", "CG_CornerDebugPrint": "iqfffssqq"}

CASES = [{"name": "CG_DrawChangelistMismatch", "ret": "void", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
          "inputs": inputs(3685)}]
