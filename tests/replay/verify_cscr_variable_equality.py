"""Store script equality for scalar, string, object, vector, animation and function operands."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Scr_EvalEquality"]
# Function, gScrVarGlob/Pub, strings, vectors, script pointers, helper hooks and IAT slots.
RVAS = {
    "t6mp_msstore": (0x50E260, 0x2483A00, 0x2483E00, 0x2275610, 0x2275680, 0x2EFEE08, 0x50DAA0,
                     0x50D080, 0x50B120, 0x505BC0, 0x505AF0, 0x465D00, 0x8A7698, 0x8A76C0),
    "t6zm_msstore": (0x50F3F0, 0x2481A80, 0x2481E80, 0x2273690, 0x2273700, 0x2EFCE88, 0x50EC30,
                     0x50E210, 0x50C2B0, 0x506D50, 0x506C80, 0x4669F0, 0x8A5698, 0x8A56C0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        sources = ["clientscript/cscr_variable_compare_store.cpp", "clientscript/cscr_variable_equality_store.cpp"]
        lib = replay.build("cscr_variable_equality_probe.cpp", tmp, sources)
        rvas = (C.c_uint * 14)(*RVAS[build])
        for address, name in zip(rvas[6:], ("Error", "Free", "String", "Node", "Alloc", "Index")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        for address, hook in zip(rvas[12:], (lib.LockHook, lib.UnlockHook)):
            replay.set_pointer(mem, address, C.cast(hook, C.c_void_p).value)
        lib.EqualityRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 6 + [C.c_void_p]
        lib.EqualityRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 40)(), (C.c_uint * 40)()
            lib.EqualityRun(replay.base_of(mem), rvas, *args, a)
            lib.EqualityRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for flags in range(8):
                for kind in range(14):
                    for x, y in ((1, 1), (1, 2), (2, 1), (1, 3)):
                        check(inst, kind, kind, x, y, flags)
                for kind in (6, 7):
                    check(inst, 4, kind, 1, 1, flags)
            for x, y in ((0, 0x358637BC), (0, 0x358637BD), (0, 0x358637BE), (0x7FC00000, 0)):
                check(inst, 6, 6, x, y, 0)
        print(f"{build} script equality and reference handling identical")


if __name__ == "__main__":
    main(sys.argv[1])
