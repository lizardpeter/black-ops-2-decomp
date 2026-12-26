"""Replay picture, stencil, UI quad, list reservation and shader constant commands."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["R_AddCmdDrawStretchCompositeInternal", "R_AddCmdDrawStretchPicWInternal",
         "store_R_AddCmdDrawStretchPicRotateXYInternal", "R_AddCmdDrawQuadPicWInternal",
         "R_AddCmdDrawUIQuadsInternal", "R_AddCmdDrawQuadList2DInternal", "R_AddCmdSetShaderConstantSetInternal"]
# Functions, s_cmdList, g_ui3dStack, g_ui3d_windows, default material, color permutation, memcpy.
RVAS = {
    "t6mp_msstore": [0x71C4B0, 0x71C5F0, 0x71C740, 0x71D0D0, 0x71DD30, 0x71DEE0, 0x71E060,
                     0x27E7290, 0x2838AD8, 0x2838700, 0x28382C8, 0x3012E70, 0x8A7A60],
    "t6zm_msstore": [0x71A060, 0x71A1A0, 0x71A2F0, 0x71AC80, 0x71B8E0, 0x71BA90, 0x71BC10,
                     0x27E5310, 0x2836B58, 0x2836780, 0x2836348, 0x3010EF0, 0x8A5A60],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:7], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("draw_commands_probe.cpp", tmp, ["gfx_d3d/r_draw_commands.cpp",
                           "gfx_d3d/r_utils_store.cpp", "universal/com_math.cpp"], defines)
        replay.set_pointer(mem, RVAS[build][-1], C.cast(lib.HostCopy, C.c_void_p).value)
        lib.CompareDrawCommands.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 13)(*RVAS[build])
        for seed in range(4096):
            failed = lib.CompareDrawCommands(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
