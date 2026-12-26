"""Store string users, lowercase conversion, live update and canonical filenames. Compare outputs,
user and reference bits, release ordering, repeated visits after head promotion and error arguments."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["SL_GetLowercaseStringOfSize", "SL_ConvertToLowercase", "Scr_SetStringLiveUpdateSafe",
         "SL_ShutdownSystem", "Scr_CreateCanonicalFilename"]
# Functions, memory tree, string globals, critical section, imports, interning, release, Com_Error, __chkstk.
RVAS = {
    "t6mp_msstore": (0x50AF10, 0x50AFD0, 0x50B230, 0x50B7E0, 0x50B910, 0x2275610, 0xA56900, 0x41FB858,
                     0x8A72F0, 0x8A72F8, 0x8A8298, 0x50ABE0, 0x50B120, 0x39AEB0, 0x8706C0),
    "t6zm_msstore": (0x50C0A0, 0x50C160, 0x50C3C0, 0x50C970, 0x50CAA0, 0x2273690, 0xA54900, 0x41F98D8,
                     0x8A52F0, 0x8A52F8, 0x8A6298, 0x50BD70, 0x50C2B0, 0x39B150, 0x86E1B0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    sources = ["clientscript/cscr_stringlist_users_store.cpp", "universal/q_shared.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_stringlist_users_probe.cpp", tmp, sources,
                           defines=("T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"))
        base = replay.base_of(mem)
        rvas = (C.c_uint * 15)(*RVAS[build])
        for addr, hook in zip(rvas[8:11], (lib.EnterHook, lib.LeaveHook, lib.LowerHook)):
            replay.set_pointer(mem, addr, C.cast(hook, C.c_void_p).value)
        for addr, hook in zip(rvas[11:14], (lib.GetHook, lib.FreeHook, lib.ErrorHook)):
            replay.hook(mem, addr, C.cast(hook, C.c_void_p).value)
        mem[rvas[14]:rvas[14] + 1] = b"\xc3"
        lib.UserRun.argtypes = [C.c_void_p, C.c_void_p, C.c_int, C.c_char_p, C.c_char_p, C.c_uint, C.c_uint, C.c_void_p]
        lib.UserRun.restype = None

        def check(op, text=b"", old=None, user=0, refs=1):
            args = op, text, old, user, refs
            a, b = (C.c_uint * 2065)(), (C.c_uint * 2065)()
            lib.UserRun(base, rvas, *args, a)
            lib.UserRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (NAMES[op], len(text), old, a[:17], b[:17])
            return a

        for text in (b"", b"MiXeD", b"A" * 255, b"B" * 512, b"C" * 8191, b"D" * 8192):
            check(0, text, user=8)
            for refs in (1, 3):
                check(1, old=text, refs=refs)
        for old in (None, b"old", b"pf01_Old", b"me_Two", b"pfNoSeparator", b"ME_Three"):
            for text in (b"OLD", b"New", b"two", b"R" * 200):
                for user in (0, 4):
                    check(2, text, old, user)
        for user in (0, 2, 4, 6):
            for refs in (1, 2):
                check(3, user=user, refs=refs)
        for name in (b"", b"///Maps\\\\MP//GAME.GSC", b"/one\tTwo\n////Three/", b"M" * 1023, b"N" * 1024 + b"tail"):
            check(4, name)
        print(f"{build} script string conversions, live updates and shutdown identical")


if __name__ == "__main__":
    main(sys.argv[1])
