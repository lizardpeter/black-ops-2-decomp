"""Box and sphere culling against the original Store cone tests."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["CullBoxFromCone", "CullBoxFromConicSectionOfSphere", "CullSphereFromCone"]
RVAS = {
    "t6mp_msstore": [0x463530, 0x463790, 0x463AB0],
    "t6zm_msstore": [0x464220, 0x464480, 0x4647A0],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas, NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cone_cull_probe.cpp", tmp, ["universal/com_cull_store.cpp"], defines)
        lib.CompareCull.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 3)(*RVAS[build])
        for seed in range(65536):
            failed = lib.CompareCull(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
