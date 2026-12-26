"""Store colour packing, depth of field coefficients and model lighting volume conversion."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["R_ConvertColorToBytes", "RB_GetSceneDepthOfFieldEquation", "R_ConvertModelLightingSample"]
RVAS = {
    # Functions, packed colour permutation, row pitch, depth delta.
    "t6mp_msstore": [0x0F2040, 0x7607E0, 0x746780, 0x3012E70, 0x43CD93C, 0x43E6098],
    "t6zm_msstore": [0x0F47A0, 0x75E320, 0x7442C0, 0x3010EF0, 0x43CB9BC, 0x43E4118],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:3], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("renderer_packing_probe.cpp", tmp, ["gfx_d3d/r_utils_store.cpp",
                           "gfx_d3d/rb_dof_equation_store.cpp", "gfx_d3d/r_model_lighting_sample.cpp"], defines)
        lib.CheckRendererPacking.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 6)(*RVAS[build])
        for seed in range(8192):
            failed = lib.CheckRendererPacking(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
