"""gfx_d3d/r_scene.cpp, Store build: R_SetupVisibilityEarly (140707E50) against the original."""
import random
import struct

from harness import OBJECTS
from store_globals import at
from unicorn import x86_const as X

STORE = ["t6mp_msstore", "t6zm_msstore"]
DPVS = 0x14265FFC0
SCALE = 0x1427F1D50
FRONT_END_DATA = 0x1427E7320
VIEW = OBJECTS + 0x4B100
CELLS = DPVS + 0xC4C4


def qsort(m, mu):
    """DpvsCachedCell::Compare's order."""
    base, num, width = (mu.reg_read(r) for r in (X.UC_X86_REG_RCX, X.UC_X86_REG_RDX, X.UC_X86_REG_R8))
    assert width == 4 and num <= 512, (num, width)
    cells = struct.unpack(f"<{num}I", bytes(mu.mem_read(base, num * 4)))
    m.program_write(base, struct.pack(f"<{num}I", *sorted(cells, key=lambda c: (c & 0x3FF, c >> 10 & 0xFFF, -(c >> 27)))))


_walk = {"cells": []}


def walk(mu):
    """R_AddWorldSurfacesPortalWalk: visits the input's cells, appending them to the cache as the walk does."""
    dpvs, cells = at(DPVS), _walk["cells"]
    count = struct.unpack("<I", bytes(mu.mem_read(dpvs + 0xC4A4, 4)))[0]
    assert mu.mem_read(dpvs + 0x29, 1)[0] == 1, "cacheCells isn't set during the walk"
    if cells:
        MACHINE().program_write(dpvs + 0xC4C4 + count * 4, struct.pack(f"<{len(cells)}I", *cells))
        MACHINE().program_write(dpvs + 0xC4A4, struct.pack("<I", count + len(cells)))
    return 0


def MACHINE():
    import sys
    return sys.modules["__main__"].MACHINE


def setup(before, scale, cells, rng):
    old = [rng.getrandbits(32) for _ in range(before)]

    def write(w):
        _walk["cells"] = cells
        w.write(VIEW, bytes(0x140) + struct.pack("<i", 37) + bytes(12))
        w.write(DPVS, bytes(0xD0D0))
        w.write(DPVS + 0xC4A4, struct.pack("<I", before))
        if old:
            w.write(CELLS, struct.pack(f"<{before}I", *old))
        w.write(SCALE, struct.pack("<f", scale))
        w.write(FRONT_END_DATA, struct.pack("<Q", 0x700000100000))
    return write


OBSERVE = {"R_SetupWorldSurfacesDpvs": "qi", "R_AddWorldSurfacesPortalWalk": "i", "R_StartCachedDpvsBatches": "ii",
           "R_SetupSunShadowGlobals": "", "R_SetupSunShadowMaps": "qq", "R_AddSunShadowSurfacesFrustumOnly": "i",
           "R_FinishSunShadowMaps": "i"}
FAKES = {**{name: (lambda mu: 0) for name in OBSERVE}, "R_AddWorldSurfacesPortalWalk": walk}


def visibility_inputs():
    rng = random.Random(707)
    out = []
    for before, found, scale, flags, shadows in (
            (0, 0, 1.0, 0, 0), (0, 1, 0.0, 0, 1), (0, 40, 0.5, 0, 1), (17, 60, 0.0, 0x41, 1), (100, 200, 2.0, 0x41, 0),
            (3, 0, float("nan"), 0, 1), (5, 5, -0.0, 0, 5)):
        # few cells, so several visits fall in one
        cells = [rng.randrange(min(256, 1 + found // 2)) | rng.getrandbits(22) << 10 for _ in range(found)]
        out.append({"args": [VIEW, flags, shadows], "setup": setup(before, scale, cells, rng)})
    return out


CASES = [
    {"name": "R_SetupVisibilityEarly", "ret": "void", "builds": STORE, "fakes": FAKES, "observe": OBSERVE, "inputs": visibility_inputs(),
     "imports": {"api-ms-win-crt-utility-l1-1-0.dll!qsort": (qsort, 0)}},
]
