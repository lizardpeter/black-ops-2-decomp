"""Store thread termination across timed, running and notification waits."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Scr_TerminateWaittillThread", "Scr_TerminateThread"]
# Functions, gScrVarGlob/Pub, gScrVmPub, script pointer table, g_EndPos, helper hooks and IAT slots.
RVAS = {
    "t6mp_msstore": (0x51AAC0, 0x51AD00, 0x2483A00, 0x2483E00, 0x2483EF0, 0x2EFEE08, 0x21E45C6,
                     0x50C380, 0x50CAB0, 0x519EF0, 0x51A540, 0x8A7698, 0x8A76C0),
    "t6zm_msstore": (0x51BC50, 0x51BE90, 0x2481A80, 0x2481E80, 0x2481F70, 0x2EFCE88, 0x21E2646,
                     0x50D510, 0x50DC40, 0x51B080, 0x51B6D0, 0x8A5698, 0x8A56C0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_vm_terminate_probe.cpp", tmp, ["clientscript/cscr_vm_terminate_store.cpp"])
        rvas = (C.c_uint * 13)(*RVAS[build])
        for address, name in zip(rvas[7:], ("Find", "Remove", "Cancel", "Terminate")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        for address, hook in zip(rvas[11:], (lib.LockHook, lib.UnlockHook)):
            replay.set_pointer(mem, address, C.cast(hook, C.c_void_p).value)
        lib.TerminateRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 5 + [C.c_void_p]
        lib.TerminateRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 160)(), (C.c_uint * 160)()
            lib.TerminateRun(replay.base_of(mem), rvas, *args, a)
            lib.TerminateRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for flags in range(8):
                for target in (1, 2, 3):
                    check(0, inst, 15, target, flags)
                    for kind in (14, 15, 16, 22):
                        check(1, inst, kind, target, flags)
        print(f"{build} termination of live, notified and timed threads identical")


if __name__ == "__main__":
    main(sys.argv[1])
