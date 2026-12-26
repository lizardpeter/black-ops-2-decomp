"""Compare the Store composite filters, including shader constants at each draw boundary."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["RB_FlameFX", "RB_ElectrifiedFX", "RB_TransportedFX", "RB_PoisonFX"]
# Functions, rgp, targets, source and state, flame scale, poison pulse and X offset.
RVAS = {
    "t6mp_msstore": [0x760070, 0x760360, 0x7605A0, 0x75F5A0, 0x282E600, 0x2C3F790, 0x2C46840, 0x2C41420,
                     0x27E6EA8, 0x27E6D20, 0x27E70E0],
    "t6zm_msstore": [0x75DBB0, 0x75DEA0, 0x75E0E0, 0x75D0E0, 0x282C680, 0x2C3D810, 0x2C448C0, 0x2C3F4A0,
                     0x27E4F28, 0x27E4DA0, 0x27E5160],
}
# R_SetRenderTarget, RB_Filter, then the atof, sinf and cosf import slots.
CALLS = {
    "t6mp_msstore": [0x766F00, 0x72C470, 0x8A7DD8, 0x8A7F70, 0x8A7F68],
    "t6zm_msstore": [0x764A40, 0x72A020, 0x8A5DD8, 0x8A5F70, 0x8A5F68],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:4], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("compositefx_probe.cpp", tmp, ["gfx_d3d/rb_compositefx.cpp", "universal/dvar.cpp"], defines)
        hooks = [lib.SetTarget, lib.Filter, lib.HostAtof, lib.HostSin, lib.HostCos]
        for i, (rva, hook) in enumerate(zip(CALLS[build], hooks, strict=True)):
            patch = replay.hook if i < 2 else replay.set_pointer
            patch(mem, rva, C.cast(hook, C.c_void_p).value)
        lib.RunComposite.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * len(RVAS[build]))(*RVAS[build])
        for seed in range(1024):
            failed = lib.RunComposite(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
