"""Store script system shutdown with timed and paused threads and object release."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Scr_ShutdownSystem"]
# Function, gScrVarGlob/Pub, gScrVmPub, pointer table, helper hooks and IAT slots.
RVAS = {
    "t6mp_msstore": (0x51C510, 0x2483A00, 0x2483E00, 0x2483EF0, 0x2EFEE08, 0x50FFE0, 0x50CA40,
                     0x5120A0, 0x50C380, 0x50CAB0, 0x51A540, 0x50D080, 0x51B860, 0x50CCA0, 0x512D30, 0x8A7698, 0x8A76C0),
    "t6zm_msstore": (0x51D6A0, 0x2481A80, 0x2481E80, 0x2481F70, 0x2EFCE88, 0x511170, 0x50DBD0,
                     0x513230, 0x50D510, 0x50DC40, 0x51B6D0, 0x50E210, 0x51C9F0, 0x50DE30, 0x513EC0, 0x8A5698, 0x8A56C0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        sources = ["clientscript/cscr_vm_shutdown_store.cpp"]
        lib = replay.build("cscr_vm_shutdown_probe.cpp", tmp, sources)
        rvas = (C.c_uint * 17)(*RVAS[build])
        hooks = ("Entity", "Child", "Prune", "Find", "Remove", "Terminate", "Free", "Cancel", "Clear", "Init")
        for address, name in zip(rvas[5:], hooks):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        for address, hook in zip(rvas[15:], (lib.LockHook, lib.UnlockHook)):
            replay.set_pointer(mem, address, C.cast(hook, C.c_void_p).value)
        lib.ShutdownRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 4 + [C.c_void_p]
        lib.ShutdownRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 200)(), (C.c_uint * 200)()
            lib.ShutdownRun(replay.base_of(mem), rvas, *args, a)
            lib.ShutdownRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for flags in range(4):
                for mode in range(4):
                    for complete in (0, 1):
                        check(inst, mode, complete, flags)
        print(f"{build} full and partial script system shutdown identical")


if __name__ == "__main__":
    main(sys.argv[1])
