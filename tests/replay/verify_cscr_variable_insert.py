"""Store game variable initialization and ordered script array insertion."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Scr_AllocGameVariable", "ArrayInsertVariable"]
# Functions, gScrVarGlob/Pub and helper hooks.
RVAS = {
    "t6mp_msstore": (0x5121E0, 0x512290, 0x2483A00, 0x2483E00, 0x50C440, 0x50CEE0, 0x129A70, 0x129B10, 0x50C6A0, 0x510580),
    "t6zm_msstore": (0x513370, 0x513420, 0x2481A80, 0x2481E80, 0x50D5D0, 0x50E070, 0x12C3A0, 0x12C440, 0x50D830, 0x511710),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_variable_insert_probe.cpp", tmp, ["clientscript/cscr_variable_insert_store.cpp"])
        rvas = (C.c_uint * 10)(*RVAS[build])
        for address, name in zip(rvas[4:], ("Child", "Object", "Add", "Drop", "New", "Find")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        lib.InsertRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 4 + [C.c_void_p]
        lib.InsertRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 96)(), (C.c_uint * 96)()
            lib.InsertRun(replay.base_of(mem), rvas, *args, a)
            lib.InsertRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for index in (0, 1, 2, 3, 4, 8):
                check(0, inst, index, 0)
                for kind in (1, 2, 4, 7):
                    check(1, inst, index, kind)
        print(f"{build} game variable allocation and script array insertion identical")


if __name__ == "__main__":
    main(sys.argv[1])
