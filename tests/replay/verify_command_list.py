"""Render command allocation, UI3D counters, command headers and payloads."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["R_AddCmdSetCustomConstantInternal", "R_AddCmdBeginViewInternal", "R_AddCmdSetViewportValuesInternal",
         "R_AddCmdSetScissorValuesInternal", "R_AddCmdClearScreenInternal", "R_AddCmdProjectionSet2DInternal"]
# Entry points followed by s_cmdList, g_ui3dStack and g_ui3d_windows.
RVAS = {
    "t6mp_msstore": [0x71D1D0, 0x71D290, 0x71D340, 0x71D400, 0x71DC60, 0x71DFB0, 0x27E7290, 0x2838AD8, 0x2838700],
    "t6zm_msstore": [0x71AD80, 0x71AE40, 0x71AEF0, 0x71AFB0, 0x71B810, 0x71BB60, 0x27E5310, 0x2836B58, 0x2836780],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:6], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("command_list_probe.cpp", tmp, ["gfx_d3d/r_command_list.cpp"], defines)
        lib.CompareCommands.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 9)(*RVAS[build])
        for seed in range(1024):
            failed = lib.CompareCommands(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
