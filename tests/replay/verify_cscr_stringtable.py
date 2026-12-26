"""Store script string table. Exercise the complete chain and free list transitions for lookup,
interning and release, with both content and length collisions, promotion and displacement."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["SL_ConvertToString", "GetHashCode", "SL_Shutdown", "SL_FindStringOfSize", "SL_GetStringOfSize", "SL_FreeString"]
# Functions, gScrStringGlob, scrMemTreePub, critical section, enter/leave imports, MT allocation, release,
# script variable dump, Com_Error, memcmp and memcpy.
RVAS = {
    "t6mp_msstore": (0x50A910, 0x50A930, 0x50A9A0, 0x50A9B0, 0x50ABE0, 0x50B120, 0xA56900, 0x2275610,
                     0x41FB858, 0x8A72F0, 0x8A72F8, 0x505AF0, 0x505BC0, 0x50BB20, 0x39AEB0, 0x870AB4, 0x870AA2),
    "t6zm_msstore": (0x50BAA0, 0x50BAC0, 0x50BB30, 0x50BB40, 0x50BD70, 0x50C2B0, 0xA54900, 0x2273690,
                     0x41F98D8, 0x8A52F0, 0x8A52F8, 0x506C80, 0x506D50, 0x50CCB0, 0x39B150, 0x86E5A4, 0x86E592),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_stringtable_probe.cpp", tmp, ["clientscript/cscr_stringtable_store.cpp"])
        base = replay.base_of(mem)
        rvas = (C.c_uint * 17)(*RVAS[build])
        for addr, hook in zip(rvas[9:11], (lib.EnterHook, lib.LeaveHook)):
            replay.set_pointer(mem, addr, C.cast(hook, C.c_void_p).value)
        for addr, name in zip(rvas[11:], ("Alloc", "Free", "Dump", "Error", "Compare", "Copy")):
            replay.hook(mem, addr, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        lib.TableRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 6 + [C.c_void_p]
        lib.TableRun.restype = None
        result = C.c_uint * (11 + 2 * 0xC000 + 600)

        def check(op, count=0, target=0, length=5, user=0, flags=0):
            args = op, count, target, length, user, flags
            a, b = result(), result()
            lib.TableRun(base, rvas, *args, a)
            lib.TableRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (NAMES[op], args, a[:11], b[:11],
                                          next(i for i in range(len(a)) if a[i] != b[i]))
            return a[:11]

        for target in (0, 1, 3):
            check(0, target=target)
        for length in (0, 1, 5, 255, 256, 257, 300):
            for flags in (0, 4):
                check(1, length=length, flags=flags)
        assert check(2)[1] == 0
        for length in (5, 256, 300):
            for count in (-1, 0, 1, 3):
                for target in range(4):
                    check(3, count, target, length)
                    for user in (0, 2, 4, 6):
                        check(4, count, target, length, user)
                    if target < count:
                        for flags in (0, 1, 2):
                            check(5, count, target, length, flags=flags)
        for count in (-1, 3):
            assert check(4, count, 3, flags=1)[9:] == [1, 1]  # no slots: dump, ERR_DROP
        assert check(3, 1, flags=8)[0] == 0  # length mismatch, even if the bytes match
        print(f"{build} string table, references, free chains and lock traffic identical")


if __name__ == "__main__":
    main(sys.argv[1])
