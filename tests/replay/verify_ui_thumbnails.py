"""Exercise thumbnail slots, theater preview buffers, render targets and file metadata."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("UI_ScreenshotThumbnailResetAll", "UI_SetupThumbnailsForManageSegments_f",
         "UI_SetupThumbnailsForFileshareSave_f", "UI_AddThumbnail_f", "UI_ResetThumbnailViewer_f")
RVAS = {
    "t6mp_msstore": (0x414AC0, 0x414FD0, 0x415090, 0x415280, 0x415490),
    "t6zm_msstore": (0x415E20, 0x416330, 0x4163F0, 0x4165E0, 0x4167F0),
}
# Demo, temp render targets, screenshot slots, keys, viewer controller, active, atoi, _atoi64.
LAYOUT = {
    "t6mp_msstore": (0x25A3280, 0x444EB00, 0x4115070, 0x4115570, 0x4115754, 0x4115758, 0x8A7DC0, 0x8A7E18),
    "t6zm_msstore": (0x25A1300, 0x444CB80, 0x41130F0, 0x41135F0, 0x41137D4, 0x41137D8, 0x8A5DC0, 0x8A5E18),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_WIN64", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build == "t6zm_msstore":
        defines.append("T6_STORE_ZM")
    sources = ["ui/ui_thumbnails_store.cpp", "qcommon/cmd.cpp", "universal/q_shared.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("ui_thumbnails_probe.cpp", tmp, sources, defines)
        lib.CheckThumbnail.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_void_p, C.c_uint, C.c_uint]
        layout = (C.c_uint * 6)(*LAYOUT[build][:6])
        replay.set_pointer(mem, LAYOUT[build][-2], C.cast(lib.ToInt, C.c_void_p).value)
        replay.set_pointer(mem, LAYOUT[build][-1], C.cast(lib.ToLong, C.c_void_p).value)
        assert not lib.StartCommands(0xB0)
        try:
            for op, rva in enumerate(RVAS[build]):
                for seed in range(4096):
                    diff = lib.CheckThumbnail(mem.addr, layout, mem.addr + rva, op, seed)
                    assert not diff, (NAMES[op], seed, diff)
                print(NAMES[op], "4096 inputs identical", flush=True)
        finally:
            assert not lib.EndCommands()


if __name__ == "__main__":
    main(sys.argv[1])
