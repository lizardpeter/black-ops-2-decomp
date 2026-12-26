"""Gaussian pass generation and all target, texture, tap and draw side effects."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["RB_GenerateGaussianFilterChain", "RB_GaussianFilter"]
# Functions, symmetric materials, render targets, source and state.
RVAS = {
    "t6mp_msstore": [0x769980, 0x76A080, 0x28384C0, 0x2C3F790, 0x2C46840, 0x2C41420],
    "t6zm_msstore": [0x7674C0, 0x767BC0, 0x2836540, 0x2C3D810, 0x2C448C0, 0x2C3F4A0],
}
CALLS = {
    "t6mp_msstore": [0x766F00, 0x764D30, 0x72B8F0, 0x73D680, 0x72C680, 0x8A7F28, 0x8706C0],
    "t6zm_msstore": [0x764A40, 0x762870, 0x7294A0, 0x73B1B0, 0x72A230, 0x8A5F28, 0x86E1B0],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:2], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("gaussian_probe.cpp", tmp, ["gfx_d3d/rb_gaussian.cpp",
                                                       "gfx_d3d/rb_imagefilter_store.cpp"], defines)
        calls = CALLS[build]
        for rva, hook in zip(calls[:5], [lib.Target, lib.Set2D, lib.DrawPic, lib.End, lib.Resolve], strict=True):
            replay.hook(mem, rva, C.cast(hook, C.c_void_p).value)
        replay.set_pointer(mem, calls[5], C.cast(lib.HostExp, C.c_void_p).value)
        mem[calls[6]] = 0xC3  # the Windows stack probe has no work on the host stack, preserves rax
        lib.RunGaussian.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 6)(*RVAS[build])
        for seed in range(1536):
            failed = lib.RunGaussian(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[int(failed in (2, 3))], failed)


if __name__ == "__main__":
    main(sys.argv[1])
