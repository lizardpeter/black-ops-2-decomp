"""Signed pitch, yaw, roll and conversion to and from axis vectors."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["QuatLerp", "AngleVectors", "QuatToAxis", "AxisToSignedAngles", "vectosignedangles", "vectosignedpitch"]
# Functions, packed sin/cos, single sin/cos and the atan2f import.
RVAS = {
    "t6mp_msstore": [0x4633E0, 0x464B70, 0x464E60, 0x464FE0, 0x465130, 0x465200, 0x890DA3, 0x890D60, 0x8A7F60],
    "t6zm_msstore": [0x4640D0, 0x465860, 0x465B50, 0x465CD0, 0x465E20, 0x465EF0, 0x88E893, 0x88E850, 0x8A5F60],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:6], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("signed_rotation_probe.cpp", tmp, ["universal/com_quat_lerp_store.cpp",
                                                              "universal/com_anglevectors_store.cpp"], defines)
        replay.set_pointer(mem, RVAS[build][-1], C.cast(lib.HostAtan, C.c_void_p).value)
        lib.RunSignedRotation.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 9)(*RVAS[build])
        for seed in range(32768):
            failed = lib.RunSignedRotation(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
