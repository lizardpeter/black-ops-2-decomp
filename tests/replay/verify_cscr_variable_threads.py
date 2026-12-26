"""Store thread cleanup, endons, entity unlinking and deferred release."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Scr_KillThread", "Scr_FreeEntityNum", "Scr_FreeEntityList"]
# Functions, gScrVarGlob, gScrVarPub, gScrClassMap and helper hooks.
RVAS = {
    "t6mp_msstore": (0x50CD30, 0x50FEE0, 0x50FFE0, 0x2483A00, 0x2483E00, 0x90C9B0,
                     0x50C380, 0x50CAB0, 0x50CBB0, 0x50D080, 0x51A020, 0x51B860),
    "t6zm_msstore": (0x50DEC0, 0x511070, 0x511170, 0x2481A80, 0x2481E80, 0x90A9B0,
                     0x50D510, 0x50DC40, 0x50DD40, 0x50E210, 0x51B1B0, 0x51C9F0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_variable_threads_probe.cpp", tmp, ["clientscript/cscr_variable_threads_store.cpp"])
        rvas = (C.c_uint * 12)(*RVAS[build])
        for address, name in zip(rvas[6:], ("Find", "Remove", "Clear", "Free", "Cancel", "List")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        lib.CleanupRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 4 + [C.c_void_p]
        lib.CleanupRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 256)(), (C.c_uint * 256)()
            lib.CleanupRun(replay.base_of(mem), rvas, *args, a)
            lib.CleanupRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for mode in range(4):
                check(0, inst, mode, 0)
                for entity in (-1, 0, 837, 0x7FFFFF):
                    check(1, inst, mode, entity)
                check(2, inst, mode, 0)
        print(f"{build} endon cleanup, entity unlinking and deferred release identical")


if __name__ == "__main__":
    main(sys.argv[1])
