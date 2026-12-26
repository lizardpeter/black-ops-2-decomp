"""Replay Store normal CDF, direction quantization and rotation about an axis."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["I_fnormCDF", "DirToByte", "RotatePointAroundVector"]
# Functions, packed sin/cos, bytedirs and exp import.
RVAS = {
    "t6mp_msstore": [0x460930, 0x460C30, 0x460CD0, 0x890D60, 0xA55800, 0x8A7FF8],
    "t6zm_msstore": [0x461620, 0x461920, 0x4619C0, 0x88E850, 0xA53800, 0x8A5FF8],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:3], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("direction_probe.cpp", tmp, ["universal/com_math.cpp", "universal/com_geometry_store.cpp",
                                                       "universal/com_direction_store.cpp"], defines)
        replay.set_pointer(mem, RVAS[build][-1], C.cast(lib.HostExp, C.c_void_p).value)
        lib.CompareDirections.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 6)(*RVAS[build])
        for seed in range(32768):
            failed = lib.CompareDirections(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
