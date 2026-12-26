"""Compare screenshot viewer state, download requests, callbacks and command parsing."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("UI_Screenshot_Success", "UI_Screenshot_Failure", "UI_ScreenshotDownload",
         "UI_ScreenshotViewerDownload_f", "UI_ScreenshotViewerAbortDownload_f")
RVAS = {
    "t6mp_msstore": (0x414750, 0x414760, 0x414780, 0x414A00, 0x414AB0),
    "t6zm_msstore": (0x415AB0, 0x415AC0, 0x415AE0, 0x415D60, 0x415E10),
}
# Local viewer, atoi, _atoi64, Hunk_AllocAlign, file share readiness, read and abort.
LAYOUT = {
    "t6mp_msstore": (0x4115760, 0x8A7DC0, 0x8A7E18, 0x4656E0, 0x57C6B0, 0x5AAA00, 0x4148A0),
    "t6zm_msstore": (0x41137E0, 0x8A5DC0, 0x8A5E18, 0x4663D0, 0x57D860, 0x5A98E0, 0x415C00),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build == "t6zm_msstore":
        defines.append("T6_STORE_ZM")
    sources = ["ui/ui_screenshot_download_store.cpp", "qcommon/cmd.cpp", "universal/q_shared.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("ui_screenshot_download_probe.cpp", tmp, sources, defines)
        lib.CheckDownload.argtypes = [C.c_void_p] * 4 + [C.c_uint, C.c_uint]
        own, atoi, atoi64, *hooks = LAYOUT[build]
        replay.set_pointer(mem, atoi, C.cast(lib.ToInt, C.c_void_p).value)
        replay.set_pointer(mem, atoi64, C.cast(lib.ToLong, C.c_void_p).value)
        for rva, target in zip(hooks, (lib.Allocate, lib.Ready, lib.Read, lib.Cancel), strict=True):
            replay.hook(mem, rva, C.cast(target, C.c_void_p).value)
        callbacks = [mem.addr + x for x in RVAS[build][:2]]
        assert not lib.StartCommands(0xB0)
        try:
            for op, rva in enumerate(RVAS[build]):
                for seed in range(4096):
                    diff = lib.CheckDownload(mem.addr + rva, mem.addr + own, *callbacks, op, seed)
                    assert not diff, (NAMES[op], seed, diff)
                print(NAMES[op], "4096 inputs identical", flush=True)
        finally:
            assert not lib.EndCommands()


if __name__ == "__main__":
    main(sys.argv[1])
