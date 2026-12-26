"""Replay cursor, text effects and circular console-buffer render commands."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["R_AddCmdDrawTextWithCursorInternal", "R_AddCmdDrawTextWithEffectsInternal",
         "R_AddCmdDrawTextWithCOD7TypeWriterEffectsInternal", "R_AddCmdDrawTextWithRedactEffectsInternal",
         "R_AddCmdDrawConsoleTextInternal"]
# Functions, s_cmdList, g_ui3dStack, g_ui3d_windows, color permutation, r_dualPlayActive, memcpy and atoi.
RVAS = {
    "t6mp_msstore": [0x71C880, 0x71CAA0, 0x71CC10, 0x71CD70, 0x71CEF0, 0x27E7290,
                     0x2838AD8, 0x2838700, 0x3012E70, 0x27E6D70, 0x8A7A60, 0x8A7DC0],
    "t6zm_msstore": [0x71A430, 0x71A650, 0x71A7C0, 0x71A920, 0x71AAA0, 0x27E5310,
                     0x2836B58, 0x2836780, 0x3010EF0, 0x27E4DF0, 0x8A5A60, 0x8A5DC0],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:5], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("text_commands_probe.cpp", tmp, ["gfx_d3d/r_text_commands.cpp",
                           "gfx_d3d/r_utils_store.cpp", "universal/dvar.cpp"], defines)
        replay.set_pointer(mem, RVAS[build][-2], C.cast(lib.HostCopy, C.c_void_p).value)
        replay.set_pointer(mem, RVAS[build][-1], C.cast(lib.HostAtoi, C.c_void_p).value)
        lib.CompareTextCommands.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        rvas = (C.c_uint * 12)(*RVAS[build])
        for seed in range(4096):
            failed = lib.CompareTextCommands(mem.addr, rvas, seed)
            assert not failed, (build, seed, NAMES[failed - 1])


if __name__ == "__main__":
    main(sys.argv[1])
