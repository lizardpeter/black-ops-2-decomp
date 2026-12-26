"""Compare the full lit-technique table and cached-cell ordering including ties."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["R_SetDefaultLitTechTypes", "DpvsCachedCell::Compare"]
RVAS = {
    "t6mp_msstore": [0x757D70, 0x6F6170, 0x2C402F0, 0x8A79E0],
    "t6zm_msstore": [0x7558B0, 0x6F3770, 0x2C3E370, 0x8A59E0],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:2], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("draw_method_probe.cpp", tmp, ["gfx_d3d/r_draw_method.cpp", "gfx_d3d/r_cached_cell.cpp"],
                           defines)
        replay.set_pointer(mem, RVAS[build][-1], C.cast(lib.HostSet, C.c_void_p).value)
        lib.CompareDrawMethod.argtypes = [C.c_void_p, C.POINTER(C.c_uint)]
        rvas = (C.c_uint * 4)(*RVAS[build])
        failed = lib.CompareDrawMethod(mem.addr, rvas)
        assert not failed, (build, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
