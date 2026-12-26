"""Store trajectory positions, velocity deltas and origin limits compared bit for bit."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["BG_EvaluateTrajectory", "BG_EvaluateTrajectoryDelta", "BG_ValidateOrigin"]
# The three functions, normal/low/moon gravity dvars, Com_Error, sinf, cosf, atof.
RVAS = {
    "t6mp_msstore": (0x61F900, 0x61FE80, 0x620160, 0x265CF28, 0x265CAC0, 0x265CE80,
                     0x39AEB0, 0x8A7F70, 0x8A7F68, 0x8A7DD8),
    "t6zm_msstore": (0x61F160, 0x61F6E0, 0x61F9C0, 0x265AFA8, 0x265AB40, 0x265AF00,
                     0x39B150, 0x8A5F70, 0x8A5F68, 0x8A5DD8),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("trajectory_probe.cpp", tmp, ["bgame/bg_misc_store.cpp", "universal/dvar.cpp"], defines)
        replay.hook(image, rvas[6], C.cast(lib.ErrorHook, C.c_void_p).value)
        for rva, hook in zip(rvas[7:], (lib.HostSin, lib.HostCos, lib.HostAtof)):
            replay.set_pointer(image, rva, C.cast(hook, C.c_void_p).value)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckTrajectory.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(16384):
            failed = lib.CheckTrajectory(image.addr, addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
