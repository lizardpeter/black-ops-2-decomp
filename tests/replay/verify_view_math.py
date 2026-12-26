"""Replay Store view matrix construction, angle interpolation and position tests."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["LinearTrackAngle", "MatrixForViewer", "AngleDelta", "Axis4ToAngles", "IsPosInsideArc"]
# Functions, packed sin/cos and the atan2f import.
RVAS = {
    "t6mp_msstore": [0x460A10, 0x462AC0, 0x462D20, 0x462EC0, 0x463010, 0x890DA3, 0x8A7F60],
    "t6zm_msstore": [0x461700, 0x4637B0, 0x463A10, 0x463BB0, 0x463D00, 0x88E893, 0x8A5F60],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:5], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("view_math_probe.cpp", tmp, ["universal/com_math.cpp", "universal/com_rotation_store.cpp",
                                                        "universal/com_math_view_store.cpp"], defines)
        replay.set_pointer(mem, RVAS[build][-1], C.cast(lib.HostAtan, C.c_void_p).value)
        lib.RunViewMath.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 7)(*RVAS[build])
        for seed in range(32768):
            failed = lib.RunViewMath(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
