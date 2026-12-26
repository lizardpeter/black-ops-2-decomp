"""Compare Store helicopter camera clipping and missile rotation, including the complete trace sequence."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["CM_GetHeliHeight", "BG_ClipCameraToHeliPatch", "BG_UpdateClientControlledMissile"]
# Functions, CM_TransformedBoxTrace, patch count and array, sine pair, sincosf, atan2f import.
RVAS = {
    "t6mp_msstore": (0x38F000, 0x622F30, 0x622B70, 0x3890B0, 0x1EF8618, 0x1EF88E0, 0x890DA3, 0x890D60, 0x8A7F60),
    "t6zm_msstore": (0x38F3D0, 0x622790, 0x6223D0, 0x389480, 0x1EF6698, 0x1EF6960, 0x88E893, 0x88E850, 0x8A5F60),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["bgame/bg_misc_store.cpp", "qcommon/cm_trace_store.cpp", "universal/com_math.cpp",
                   "universal/com_rotation_store.cpp"]
        lib = replay.build("heli_patch_probe.cpp", tmp, sources, defines + ("_WIN64",))
        replay.hook(image, rvas[3], C.cast(lib.TraceHook, C.c_void_p).value)
        replay.set_pointer(image, rvas[8], C.cast(lib.HostAtan, C.c_void_p).value)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckPatch.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(32768):
            failed = lib.CheckPatch(image.addr, addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
