"""Corona quad reservation and view-projection calculations in the Store renderer."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["RB_SetTessQuad", "RB_TessCoronaBillboard"]
RVAS = {
    "t6mp_msstore": [0x724330, 0x724430, 0x283E660, 0x2C46840, 0x27F1B60],
    "t6zm_msstore": [0x721EE0, 0x721FE0, 0x283C6E0, 0x2C448C0, 0x27EFBE0],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:2], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("corona_billboard_probe.cpp", tmp, ["gfx_d3d/rb_corona_billboard.cpp"], defines)
        lib.CompareBillboards.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 5)(*RVAS[build])
        for seed in range(16384):
            failed = lib.CompareBillboards(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
