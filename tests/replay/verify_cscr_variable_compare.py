"""Store script pair conversion and ordered numeric and string comparisons."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["Scr_CastWeakerPair2", "Scr_EvalLess", "Scr_EvalGreater"]
# Functions, string pool, vector pool, type errors, allocation, pointer indexing and string release.
RVAS = {
    "t6mp_msstore": (0x50DBE0, 0x50E7B0, 0x50E9C0, 0x2275610, 0x2275680, 0x50DAA0, 0x505AF0, 0x465D00, 0x50B120),
    "t6zm_msstore": (0x50ED70, 0x50F940, 0x50FB50, 0x2273690, 0x2273700, 0x50EC30, 0x506C80, 0x4669F0, 0x50C2B0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        sources = ["clientscript/cscr_variable_compare_store.cpp", "universal/q_shared.cpp"]
        defines = ("T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf")
        lib = replay.build("cscr_variable_compare_probe.cpp", tmp, sources, defines=defines)
        rvas = (C.c_uint * 9)(*RVAS[build])
        for address, name in zip(rvas[5:], ("Error", "Alloc", "Index", "Free")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        lib.CompareRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 6 + [C.c_void_p]
        lib.CompareRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 24)(), (C.c_uint * 24)()
            lib.CompareRun(replay.base_of(mem), rvas, *args, a)
            lib.CompareRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for op in range(3):
                for a, b in ((7, 6), (6, 7), (4, 7), (6, 4), (4, 6), (7, 4), (5, 1), (6, 6), (7, 7)):
                    for x, y in ((-4, 3), (8, 8), (0x7FC00000, 0x3F800000), (0x7F800000, 0x80000000)):
                        check(op, inst, a, b, x, y)
                for kind in (2, 3):
                    for x in range(1, 5):
                        for y in range(1, 5):
                            check(op, inst, kind, kind, x, y)
        print(f"{build} pair coercion and ordered script comparisons identical")


if __name__ == "__main__":
    main(sys.argv[1])
