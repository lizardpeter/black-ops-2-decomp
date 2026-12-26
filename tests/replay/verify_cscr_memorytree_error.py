"""Store script allocation failures, on and off the server thread with cached and uncached thread ids."""
import ctypes as C
import pathlib
import sys

import replay

# Entry, gScrVmPub, scr_errorMessage, server thread id, GetCurrentThreadId IAT, dump, error, message and Com_Error.
RVAS = {
    "t6mp_msstore": (0x5059C0, 0x2483EF0, 0x42641B0, 0x406FC18, 0x8A7258, 0x50BB20, 0x513010, 0x51DD10, 0x39AEB0),
    "t6zm_msstore": (0x506B50, 0x2481F70, 0x4262230, 0x406DC98, 0x8A5258, 0x50CCB0, 0x5141A0, 0x51EEA0, 0x39B150),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "MT_AllocationError") for build, rvas in RVAS.items()]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_memorytree_error_probe.cpp", tmp, ["clientscript/cscr_memorytree_error_store.cpp"])
        rvas = (C.c_uint * 9)(*RVAS[build])
        replay.set_pointer(mem, rvas[4], C.cast(lib.IdHook, C.c_void_p).value)
        for address, hook in zip(rvas[5:], (lib.DumpHook, lib.InternalHook, lib.MessageHook, lib.ErrorHook)):
            replay.hook(mem, address, C.cast(hook, C.c_void_p).value)
        lib.ErrorRun.argtypes = [C.c_void_p, C.c_void_p, C.c_int, C.c_int, C.c_void_p]
        lib.ErrorRun.restype = None
        assert lib.TreeThread(1) == 0
        try:
            for server in (0, 1):
                for cached in (0, 1):
                    a, b = (C.c_uint * 71)(), (C.c_uint * 71)()
                    lib.ErrorRun(replay.base_of(mem), rvas, server, cached, a)
                    lib.ErrorRun(None, rvas, server, cached, b)
                    assert bytes(a) == bytes(b), (server, cached, bytes(a), bytes(b))
                    assert a[6] == server and a[5] == 1 - server
        finally:
            assert lib.TreeThread(0) == 0
        print(f"{build} memory tree thread-specific errors identical")


if __name__ == "__main__":
    main(sys.argv[1])
