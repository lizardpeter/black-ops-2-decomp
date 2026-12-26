"""Unlinking script children against Store MP and ZM. Check key and value releases, list and bucket
order, free lists and the temporary reference protecting a parent while its children are cleared."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["RemoveRefToValue", "FreeChildValuePart1", "RemoveVariableValue", "ClearObjectInternal", "ClearObject"]
# Entry points, gScrVarGlob and RemoveRefToValue(inst, type, value)
RVAS = {
    "t6mp_msstore": (0x129C40, 0x50C920, 0x50CAB0, 0x50CBB0, 0x50CCA0, 0x2483A00, 0x129B10),
    "t6zm_msstore": (0x12C570, 0x50DAB0, 0x50DC40, 0x50DD40, 0x50DE30, 0x2481A80, 0x12C440),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    *functions, glob, release = RVAS[build]
    sources = ["clientscript/cscr_variable_remove_store.cpp", "clientscript/cscr_variable_internal_store.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_variable_remove_probe.cpp", tmp, sources, fakes=["RemoveRefToValue"])
        replay.hook(mem, release, C.cast(lib.ReleaseHook, C.c_void_p).value)
        base = replay.base_of(mem)
        lib.RemoveRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 5 + [C.c_bool, C.c_bool, C.c_void_p]
        lib.RemoveRun.restype = None
        result = C.c_uint * 81

        def check(op, *args):
            a, b = result(), result()
            lib.RemoveRun(base + functions[op], base + glob, op, *args, a)
            lib.RemoveRun(None, None, op, *args, b)
            assert bytes(a) == bytes(b), (NAMES[op], args, list(a), list(b))

        for inst in range(2):
            for name in (1, 0xFFFF, 0x10014, 0x17FFF, 0x18000, 0x8100FF):
                check(0, inst, name, 0, 0, False, False)
                for array in (False, True):
                    for count in (0, 1, 3):
                        for slot in range(count):
                            for op in (1, 2):
                                check(op, inst, name, count, slot, array, False)
                        for op in (3, 4):
                            check(op, inst, name, count, 0, array, False)
                        if count:
                            check(4, inst, name, count, 0, array, True)
        print(f"{build} script child releases, siblings, bucket chains and free lists identical")


if __name__ == "__main__":
    main(sys.argv[1])
