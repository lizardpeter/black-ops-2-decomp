"""Check XYZ white points, Bradford colour adaptation and hue rotation bit for bit."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["colorTempToXYZ", "colorTempMatrix", "colorHueMatrix"]
RVAS = {
    # Functions, sincosf, start of four immutable 4x4 matrices.
    "t6mp_msstore": [0x463BB0, 0x463D50, 0x4645C0, 0x890D60, 0xA6C0C0],
    "t6zm_msstore": [0x4648A0, 0x464A40, 0x4652B0, 0x88E850, 0xA6A0F0],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:3], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("color_matrix_probe.cpp", tmp, ["universal/com_math_color_store.cpp"], defines)
        lib.CompareColors.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 5)(*RVAS[build])
        for seed in range(32768):
            failed = lib.CompareColors(mem.addr, rvas, seed)
            assert not failed, (build, seed, (NAMES + ["static matrices"])[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
