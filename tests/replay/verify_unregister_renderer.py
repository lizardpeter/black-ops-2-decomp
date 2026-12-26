"""Check renderer command removal against mixed, duplicated and empty command lists."""
import ctypes as C
from pathlib import Path
import sys

import replay

RVAS = {
    "t6mp_msstore": [0x76BCD0, 0x3F00478, 0x8A8248],
    "t6zm_msstore": [0x769810, 0x3EFE4F8, 0x8A6248],
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "R_UnregisterCmds") for build, rvas in RVAS.items()]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("unregister_renderer_probe.cpp", tmp, ["gfx_d3d/r_cmds.cpp"], defines)
        rvas = (C.c_uint * 3)(*RVAS[build])
        replay.set_pointer(mem, rvas[2], C.cast(lib.HostCompare, C.c_void_p).value)
        lib.CompareUnregister.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(4096):
            assert not lib.CompareUnregister(mem.addr, rvas, seed), (build, seed)


if __name__ == "__main__":
    main(sys.argv[1])
