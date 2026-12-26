"""Store script variable lookup and insertion. Check bucket promotion, helper calls, sibling links,
the parent's child flag and per-client entity keys with both short and wide child indices."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["FindVariable", "GetNewVariableIndexReverseInternal", "GetVariable", "FindEntityId"]
# Four functions, variable globals, class maps and the two allocation hooks.
RVAS = {
    "t6mp_msstore": (0x50C380, 0x50C750, 0x50C830, 0x510420, 0x2483A00, 0x90C9B0, 0x50C6A0, 0x50C5D0),
    "t6zm_msstore": (0x50D510, 0x50D8E0, 0x50D9C0, 0x5115B0, 0x2481A80, 0x90A9B0, 0x50D830, 0x50D760),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    *functions, glob, classes, insert2, insert3 = RVAS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_variable_lookup_probe.cpp", tmp, ["clientscript/cscr_variable_lookup_store.cpp"])
        replay.hook(mem, insert2, C.cast(lib.Insert2Hook, C.c_void_p).value)
        replay.hook(mem, insert3, C.cast(lib.Insert3Hook, C.c_void_p).value)
        base = replay.base_of(mem)
        lib.LookupRun.argtypes = [C.c_void_p] * 3 + [C.c_int] * 5 + [C.c_void_p]
        lib.LookupRun.restype = None
        result = C.c_uint * 40
        for op, address in enumerate(functions):
            cases = 0
            for inst in range(2):
                for hit in ([-2, -1] if op == 1 else [-2, -1, 0, 1, 2]):
                    for name in ([0, 15, 1791] if op == 3 else [1, 0x7FFF, 0x10123, 0xFFFFFF]):
                        for client in ([0, 1, 3] if op == 3 else [0]):
                            a, b = result(), result()
                            args = inst, hit, name, client
                            lib.LookupRun(base + address, base + glob, base + classes, op, *args, a)
                            lib.LookupRun(None, None, None, op, *args, b)
                            assert bytes(a) == bytes(b), (NAMES[op], args, list(a), list(b))
                            cases += 1
            print(f"{NAMES[op]}: {cases} identical lookups")


if __name__ == "__main__":
    main(sys.argv[1])
