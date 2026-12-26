"""Script array key commands against Store MP and ZM. Compare key ordering, errors and stack effects."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Scr_FindArrayIndex2", "Scr_AddArrayKeys", "Scr_AddFirstArrayKey", "Scr_AddNextArrayKey",
         "Scr_AddLastArrayKey", "Scr_AddPrevArrayKey"]
# Functions, gScrVarGlob, gScrVarPub, gScrVmPub, scrMemTreePub, var_typename and hooks.
RVAS = {
    "t6mp_msstore": (0x5107A0, 0x511290, 0x511450, 0x511560, 0x5116B0, 0x5117C0, 0x2483A00, 0x2483E00,
                     0x2483EF0, 0x2275610, 0x90C8E0, 0x50C380, 0x513100, 0x129A70, 0x51DB20, 0x51DBA0,
                     0x51DD10, 0x513010, 0x472000),
    "t6zm_msstore": (0x511930, 0x512420, 0x5125E0, 0x5126F0, 0x512840, 0x512950, 0x2481A80, 0x2481E80,
                     0x2481F70, 0x2273690, 0x90A8E0, 0x50D510, 0x514290, 0x12C3A0, 0x51ECB0, 0x51ED30,
                     0x51EEA0, 0x5141A0, 0x472CF0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_variable_keys_probe.cpp", tmp, ["clientscript/cscr_variable_keys_store.cpp"])
        rvas = (C.c_uint * 19)(*RVAS[build])
        for address, name in zip(rvas[11:], ("Find", "Clear", "Ref", "Make", "Add", "Message", "Error", "Format")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        lib.KeyRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 6 + [C.c_void_p]
        lib.KeyRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 53)(), (C.c_uint * 53)()
            lib.KeyRun(replay.base_of(mem), rvas, *args, a)
            lib.KeyRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, list(a), list(b))

        for inst in range(2):
            for key in (-0x7E8001, -0x7E8000, -1, 0, 0x7FFFFF, 0x800000):
                check(0, inst, 1, 7, key, 11)
            check(0, inst, 1, 6, 7, 11)
            check(0, inst, 1, 2, 11, 11)
            for first in (11, 0x10003, 0x18000, 0xFFFFFF):
                for selected in (-2, -1, 0, 1, 2):
                    for op in range(1, 6):
                        check(op, inst, selected, 7, 3, first)
        print(f"{build} script array lookup and enumeration identical")


if __name__ == "__main__":
    main(sys.argv[1])
