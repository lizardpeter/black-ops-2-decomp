"""Store physical memory for the script pools, including alignment, exact fit and failure after unlock."""
import ctypes as C
import pathlib
import sys

import replay

# Allocator, g_mem, g_overAllocatedSize, critical section, enter/leave imports, fatal boundary.
RVAS = {
    "t6mp_msstore": (0x50C180, 0x41B2500, 0x41B24FC, 0x41FB718, 0x8A72F0, 0x8A72F8, 0x49B3F0),
    "t6zm_msstore": (0x50D310, 0x41B0580, 0x41B057C, 0x41F9798, 0x8A52F0, 0x8A52F8, 0x49C060),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "Scr_AllocVariablePool") for build, rvas in RVAS.items()]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_variable_pool_probe.cpp", tmp, ["clientscript/cscr_variable_pool_store.cpp"])
        rva = (C.c_uint * 7)(*RVAS[build])
        replay.set_pointer(mem, rva[4], C.cast(lib.EnterHook, C.c_void_p).value)
        replay.set_pointer(mem, rva[5], C.cast(lib.LeaveHook, C.c_void_p).value)
        replay.hook(mem, rva[6], C.cast(lib.FatalHook, C.c_void_p).value)
        lib.PoolRun.argtypes = [C.c_void_p] * 2 + [C.c_uint] * 4 + [C.c_void_p]
        lib.PoolRun.restype = None
        for args in ((0, 0x900000, 0x700000, 128), (64, 4095, 200, 128), (1, 124, 100, 4),
                     (128, 256, 128, 128), (129, 256, 128, 128), (0, 128, 256, 4), (1, 513, 128, 512)):
            a, b = (C.c_uint * 7)(), (C.c_uint * 7)()
            lib.PoolRun(replay.base_of(mem), rva, *args, a)
            lib.PoolRun(None, rva, *args, b)
            assert list(a) == list(b), (args, list(a), list(b))
            assert a[0] == a[1] == 22 and a[2] in (0, 1)
        print(f"{build} script physical pool allocation and failure identical")


if __name__ == "__main__":
    main(sys.argv[1])
