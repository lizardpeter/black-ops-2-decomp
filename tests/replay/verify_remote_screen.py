"""Replay renderer event signaling, nested updates and acknowledgement ordering."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["R_BeginRemoteScreenUpdate", "R_EndRemoteScreenUpdate"]
# Entry points, r_glob, g_mainThreadBlocked, threadId, connection state, backendEvent[1],
# Sys_WaitRenderer, Sys_CheckQuitRequest, Sleep, GetCurrentThreadId and SetEvent.
RVAS = {
    "t6mp_msstore": [0x71E160, 0x71E200, 0x27E7330, 0xF0C108, 0x406FBF0, 0xE61798, 0x406FC58,
                     0x3C2C50, 0x49B680, 0x8A71C0, 0x8A7258, 0x8A7270],
    "t6zm_msstore": [0x71BD10, 0x71BDB0, 0x27E53B0, 0xF0A188, 0x406DC70, 0xE5F818, 0x406DCD8,
                     0x3C2F90, 0x49C2F0, 0x8A51C0, 0x8A5258, 0x8A5270],
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, rvas in RVAS.items()
             for rva, name in zip(rvas[:2], NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "T6_STORE_ZM"] if build == "t6zm_msstore" else ["T6_STORE"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("remote_screen_probe.cpp", tmp, ["gfx_d3d/r_remote_screen.cpp"], defines)
        rvas = (C.c_uint * 12)(*RVAS[build])
        for index, hook in enumerate((lib.WaitHook, lib.QuitHook), 7):
            replay.hook(mem, rvas[index], C.cast(hook, C.c_void_p).value)
        for index, hook in enumerate((lib.SleepHook, lib.ThreadHook, lib.EventHook), 9):
            replay.set_pointer(mem, rvas[index], C.cast(hook, C.c_void_p).value)
        lib.CompareRemote.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        assert lib.RemoteThread(1) == 0
        try:
            for seed in range(4096):
                failed = lib.CompareRemote(mem.addr, rvas, seed)
                assert not failed, (build, seed, NAMES[failed - 1])
        finally:
            assert lib.RemoteThread(0) == 0


if __name__ == "__main__":
    main(sys.argv[1])
