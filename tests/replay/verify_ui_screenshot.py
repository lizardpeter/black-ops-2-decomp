"""Compare screenshot lookup and exact float bits for zoom and panning."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("UI_Screenshot_GetImageAndParameters", "UI_Screenshot_SetZoom_f", "UI_Screenshot_ChangeZoom_f")
RVAS = {
    "t6mp_msstore": (0x413830, 0x413A50, 0x413AC0),
    "t6zm_msstore": (0x414B50, 0x414D70, 0x414DE0),
}
# Viewer state, images, keys, local image, clientGameStates, UI info, gamepads and atof.
LAYOUT = {
    "t6mp_msstore": (0x4115064, 0x4115070, 0x4115570, 0x4115760, 0x1EF91E0, 0x21214C0, 0x420D5A0, 0x8A7DD8),
    "t6zm_msstore": (0x41130E4, 0x41130F0, 0x41135F0, 0x41137E0, 0x1EF7260, 0x211F540, 0x420B620, 0x8A5DD8),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + (["T6_STORE_ZM"] if build == "t6zm_msstore" else [])
    sources = ["ui/ui_screenshot_store.cpp", "qcommon/cmd.cpp", "qcommon/com_clients.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("ui_screenshot_probe.cpp", tmp, sources, defines)
        lib.CheckImage.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_void_p, C.c_uint, C.c_uint]
        layout = (C.c_uint * 7)(*LAYOUT[build][:-1])
        replay.set_pointer(mem, LAYOUT[build][-1], C.cast(lib.ToFloat, C.c_void_p).value)
        assert not lib.StartCommands(0xB0)
        try:
            for op, rva in enumerate(RVAS[build]):
                for seed in range(8192):
                    diff = lib.CheckImage(mem.addr, layout, mem.addr + rva, op, seed)
                    assert not diff, (NAMES[op], seed, diff)
                print(NAMES[op], "8192 inputs identical", flush=True)
        finally:
            assert not lib.EndCommands()


if __name__ == "__main__":
    main(sys.argv[1])
