"""Replay the generic effect pass masks, full-screen and quad draws and shader buffer uploads."""
import ctypes as C
from pathlib import Path
import sys

import replay

# Function, targets, vertex and pixel mappings, source, state, program images.
RVAS = {
    "t6mp_msstore": [0x75F9C0, 0x2C3F790, 0x918E10, 0x919000, 0x2C46840, 0x2C41420, 0x444D230],
    "t6zm_msstore": [0x75D500, 0x2C3D810, 0x916E10, 0x917000, 0x2C448C0, 0x2C3F4A0, 0x444B2B0],
}
CALLS = {
    "t6mp_msstore": [0x723CB0, 0x73C410, 0x766F00, 0x72C680, 0x764D30, 0x72B6D0, 0x72C3E0],
    "t6zm_msstore": [0x721860, 0x739F40, 0x764A40, 0x72A230, 0x762870, 0x729280, 0x729F90],
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "RB_GenericFilterFX") for build, rvas in RVAS.items()]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("generic_filter_probe.cpp", tmp, ["gfx_d3d/rb_generic_filter.cpp"], defines)
        hooks = [lib.UI, lib.QR, lib.Target, lib.Resolve, lib.Set2D, lib.Quads, lib.Screen]
        for rva, hook in zip(CALLS[build], hooks, strict=True):
            replay.hook(mem, rva, C.cast(hook, C.c_void_p).value)
        lib.RunFilter.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 7)(*RVAS[build])
        for seed in range(1024):
            failed = lib.RunFilter(mem.addr, rvas, seed)
            assert not failed, (build, seed, failed)


if __name__ == "__main__":
    main(sys.argv[1])
