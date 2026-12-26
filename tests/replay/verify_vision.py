"""Vision grading and revive edge filtering against both Store exes."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["RB_SetVisionSetColorCorrection", "RB_ReviveFX"]
# Functions, temperature and hue matrices, rgp, targets, high-res flag, shader source and state.
RVAS = {
    "t6mp_msstore": [0x75AF50, 0x761540, 0x463D50, 0x4645C0, 0x282E600, 0x2C3F790, 0x27F1B60, 0x2C46840, 0x2C41420],
    "t6zm_msstore": [0x758A90, 0x75F080, 0x464A40, 0x4652B0, 0x282C680, 0x2C3D810, 0x27EFBE0, 0x2C448C0, 0x2C3F4A0],
}
CALLS = {
    "t6mp_msstore": [0x769FE0, 0x766F00, 0x72C470],
    "t6zm_msstore": [0x767B20, 0x764A40, 0x72A020],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:2], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("vision_probe.cpp", tmp, ["gfx_d3d/rb_vision.cpp"], defines)
        for rva, hook in zip(CALLS[build], [lib.Blur, lib.Target, lib.Draw], strict=True):
            replay.hook(mem, rva, C.cast(hook, C.c_void_p).value)
        lib.RunVision.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * len(RVAS[build]))(*RVAS[build])
        for seed in range(2048):
            failed = lib.RunVision(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed // 1000 - 1], failed % 1000)


if __name__ == "__main__":
    main(sys.argv[1])
