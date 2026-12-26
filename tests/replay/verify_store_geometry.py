"""Squared segment distances, perpendicular projection and Store frustum tests."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["PerpendicularVector", "PointToLineSegmentDistSq2D", "PointToLineSegmentDistSq",
         "BoxInPlanes", "SphereInPlanes"]
RVAS = {
    "t6mp_msstore": [0x461120, 0x461220, 0x461330, 0x4614B0, 0x4616B0],
    "t6zm_msstore": [0x461E10, 0x461F10, 0x462020, 0x4621A0, 0x4623A0],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas, NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("store_geometry_probe.cpp", tmp, ["universal/com_math.cpp",
                                                             "universal/com_geometry_store.cpp"], defines)
        lib.CompareGeometry.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 5)(*RVAS[build])
        for seed in range(32768):
            failed = lib.CompareGeometry(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
