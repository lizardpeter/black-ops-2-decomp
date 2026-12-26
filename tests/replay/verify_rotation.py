"""Store MP and Zombies axis conversions and skinning matrices compared bit for bit with each original."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ["AnglesToAxis", "AxisToAngles", "AxisToQuat", "Store_QuatToSkinMatrix", "Store_QuatToInverseSkinMatrix",
         "Store_ComposeSkinMatrix"]
RVAS = {
    "t6mp_msstore": [0x464D00, 0x462D70, 0x463190, 0x241470, 0x2415D0, 0x778D90],
    "t6zm_msstore": [0x4659F0, 0x463A60, 0x463E80, 0x23FC40, 0x23FDA0, 0x7768D0],
}
# Packed sine and cosine of two angles, sincosf for one angle, atan2f import.
CRT = {"t6mp_msstore": (0x890DA3, 0x890D60, 0x8A7F60), "t6zm_msstore": (0x88E893, 0x88E850, 0x8A5F60)}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas, NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("rotation_probe.cpp", tmp, ["universal/com_math.cpp", "universal/com_rotation_store.cpp",
                                                      "gfx_d3d/r_model_skin_store.cpp"], defines)
        pair, single, atan = CRT[build]
        replay.set_pointer(mem, atan, C.cast(lib.HostAtan, C.c_void_p).value)
        rvas = (C.c_uint * 8)(*RVAS[build], pair, single)
        lib.RunRotation.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(16384):
            failed = lib.RunRotation(mem.addr, rvas, seed)
            assert not failed, (seed, build, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
