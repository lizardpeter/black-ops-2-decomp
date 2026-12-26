"""Script string conversion, lookup and assignment against Store MP and ZM. Compare text including its
terminator, table call order, counts and lengths at the boundary where ids are interned or released."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["SL_FindLowercaseString", "Scr_SetString", "Scr_SetStringFromCharString",
         "SL_GetStringForInt", "SL_GetStringForVector"]
RVAS = {
    "t6mp_msstore": [0x50AB10, 0x50B540, 0x50B5F0, 0x50B6A0, 0x50B760],
    "t6zm_msstore": [0x50BCA0, 0x50C6D0, 0x50C780, 0x50C830, 0x50C8F0],
}
FUNCTIONS = [(build, f"{0x140000000 + va:X}", name)
             for build, addresses in RVAS.items() for va, name in zip(addresses, NAMES)]
# scrMemTreePub, SL_GetStringOfSize, SL_FindStringOfSize, SL_FreeString, sprintf, tolower IAT, __chkstk
HOOKS = {
    "t6mp_msstore": (0x2275610, 0x50ABE0, 0x50A9B0, 0x50B120, 0xB0350, 0x8A8298, 0x8706C0),
    "t6zm_msstore": (0x2273690, 0x50BD70, 0x50BB40, 0x50C2B0, 0xB02A0, 0x8A6298, 0x86E1B0),
}


class Result(C.Structure):
    _fields_ = [(k, C.c_uint) for k in ("id", "length", "user", "count", "releaseId", "releaseLength",
                                          "releaseOffset", "releaseOrder", "oldData", "newData")] + [
        ("text", C.c_char * 8192)]


def main(exe):
    build = pathlib.Path(exe).stem
    tree, get, find, free, fmt, lower, stack = HOOKS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_stringlist_probe.cpp", tmp, ["clientscript/cscr_stringlist_store.cpp"])
        base = replay.base_of(mem)
        for rva, hook in ((get, lib.GetHook), (find, lib.FindHook), (free, lib.FreeHook), (fmt, lib.PrintHook)):
            replay.hook(mem, rva, C.cast(hook, C.c_void_p).value)
        replay.set_pointer(mem, lower, C.cast(lib.LowerHook, C.c_void_p).value)
        mem[stack:stack + 1] = b"\xc3"  # no Windows guard pages here
        lib.StringRun.argtypes = [C.c_void_p, C.c_void_p, C.c_int, C.c_int, C.c_char_p, C.POINTER(C.c_float),
                                  C.c_ushort, C.c_ushort, C.c_int, C.POINTER(Result)]
        lib.StringRun.restype = None

        def check(op, value=0, text=b"", vector=(0, 0, 0), old=0, refs=1, length=0):
            a, b = Result(), Result()
            for result, fn, pool in ((a, base + RVAS[build][op], base + tree), (b, None, None)):
                lib.StringRun(fn, pool, op, value, text, (C.c_float * 3)(*vector), old, refs, length, C.byref(result))
            assert bytes(a) == bytes(b), (NAMES[op], value, len(text), vector, old, refs, length, a.text, b.text)
            return a

        for text in (b"", b"MIXED/Case_13", b"Q" * 8191, b"Z" * 8192):
            r = check(0, text=text)
            assert (r.id, r.count) == ((40, 1) if len(text) < 8192 else (0, 0))
        for old in (0, 2):
            for refs in (1, 3):
                for length in (0, 11, 255, 256, 511, 730):
                    for new in (0, 2, 40):
                        check(1, new, old=old, refs=refs, length=length)
                    check(2, text=b"Other entry", old=old, refs=refs, length=length)
        for x in (0, 3, -3, 10, 99, -100, 123456789, -2147483648, 2147483647):
            assert check(3, x).text == str(x).encode()
        for v in ((0, -0., 1), (1.2345678, -100., 1.5), (3e38, -1e-32, 0.000001)):
            check(4, vector=v)
        print(f"{build} script string references, conversions and lookups identical")


if __name__ == "__main__":
    main(sys.argv[1])
