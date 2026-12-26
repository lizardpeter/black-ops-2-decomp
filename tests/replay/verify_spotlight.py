"""Spotlight matrix construction and spherical quaternion interpolation."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["QuatSlerp", "SpotLightViewMatrix", "SpotLightViewMatrixDir3"]
# Functions, packed sin/cos, sinf and acosf imports.
RVAS = {
    "t6mp_msstore": [0x4622D0, 0x4624B0, 0x462800, 0x890D60, 0x8A7F70, 0x8A7F80],
    "t6zm_msstore": [0x462FC0, 0x4631A0, 0x4634F0, 0x88E850, 0x8A5F70, 0x8A5F80],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:3], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("spotlight_probe.cpp", tmp, ["universal/com_math.cpp", "universal/com_geometry_store.cpp",
                                                        "universal/com_spotlight_store.cpp"], defines)
        replay.set_pointer(mem, RVAS[build][-2], C.cast(lib.HostSin, C.c_void_p).value)
        replay.set_pointer(mem, RVAS[build][-1], C.cast(lib.HostAcos, C.c_void_p).value)
        lib.CompareSpotlights.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 6)(*RVAS[build])
        for seed in range(32768):
            failed = lib.CompareSpotlights(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
