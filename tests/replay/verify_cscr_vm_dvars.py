"""Store script truth, numeric dvar casts and individual color channels by hash and name."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Scr_IsTrue", "Scr_GetDvarInt", "Scr_GetDvarFloat", "Scr_GetDvarColorRed",
         "Scr_GetDvarColorGreen", "Scr_GetDvarColorBlue", "Scr_GetDvarColorAlpha"]
# Functions, memory tree, gScrVmPub, var_typename, helper hooks, atoi and atof IAT slots.
RVAS = {
    "t6mp_msstore": (0x513540, 0x513600, 0x513740, 0x513A50, 0x513BD0, 0x513D50, 0x513ED0, 0x2275610,
                     0x2483EF0, 0x90C8E0, 0x46B830, 0x46B8B0, 0x46A6A0, 0x46AA10, 0x129B10, 0x51DD10,
                     0x513010, 0x472000, 0x8A7DC0, 0x8A7DD8),
    "t6zm_msstore": (0x5146D0, 0x514790, 0x5148D0, 0x514BE0, 0x514D60, 0x514EE0, 0x515060, 0x2273690,
                     0x2481F70, 0x90A8E0, 0x46C520, 0x46C5A0, 0x46B390, 0x46B700, 0x12C440, 0x51EEA0,
                     0x5141A0, 0x472CF0, 0x8A5DC0, 0x8A5DD8),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    sources = ["clientscript/cscr_vm_dvars_store.cpp", "universal/dvar.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_vm_dvars_probe.cpp", tmp, sources)
        rvas = (C.c_uint * 20)(*RVAS[build])
        hooks = ("Hash", "Name", "Text", "Color", "Drop", "Message", "Error", "Format")
        for address, name in zip(rvas[10:18], hooks):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        for address, hook in zip(rvas[18:], (lib.AtoiHook, lib.AtofHook)):
            replay.set_pointer(mem, address, C.cast(hook, C.c_void_p).value)
        lib.DvarRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 5 + [C.c_void_p]
        lib.DvarRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 31)(), (C.c_uint * 31)()
            lib.DvarRun(replay.base_of(mem), rvas, *args, a)
            lib.DvarRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, list(a), list(b))
            return a

        for inst in range(2):
            for kind in (7, 6, 2):
                for payload in (0, 5, -4, 0x80000000, 0x7F800000, 0x7FC00000):
                    check(0, inst, kind, payload, 0)
            for op in range(1, 7):
                for kind in (7, 5, 2):
                    types = (0, 2, 6, 8) if op < 3 else (8, 9)
                    for dvar in types:
                        check(op, inst, kind, 2 if kind == 2 else 0xFEE17520, dvar)
                    if op == 1:
                        for dvar in (1, 7):
                            check(op, inst, kind, 2, dvar)
                    if kind != 2 and op >= 3:
                        check(op, inst, kind, 123, 0)  # absent hash defaults to white
                check(op, inst, 6, 2, 8)  # type error
        print(f"{build} script truth, typed dvars and color channels identical")


if __name__ == "__main__":
    main(sys.argv[1])
