"""Theater config string runs, direct table references, literals and dvar enumeration."""
import ctypes as C
import pathlib
import sys

import replay

# Entry, cls, configStringTable, info2, g_dvarCount, s_sortedDvars, unsigned/signed Exp-Golomb,
# MSG_WriteBigString, CCS_FindConfigStringRow.
ADDRESSES = {
    "t6mp_msstore": (0x5E25C0, 0x2CB7C80, 0x4129C70, 0x3FCF5A0, 0x2161680, 0x413FEF0, 0x3AC860,
                     0x3AC9A0, 0x3ACFE0, 0x43B430),
    "t6zm_msstore": (0x5E1D20, 0x2CB5D00, 0x4127CF0, 0x3FCD620, 0x215F700, 0x413DF70, 0x3ACBA0,
                     0x3ACCE0, 0x3AD320, 0x43C7E0),
}
# __chkstk, memcpy, tolower, Dvar_Sort, Dvar_InfoStringSingle_Big.
HOOKS = {
    "t6mp_msstore": (0x8706C0, 0x8A7A60, 0x8A8298, 0x46A360, 0x3A92D0),
    "t6zm_msstore": (0x86E1B0, 0x8A5A60, 0x8A6298, 0x46B050, 0x3A95D0),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "Demo_WriteConfigStrings")
             for build, rvas in ADDRESSES.items()]


def main(exe):
    build = pathlib.Path(exe).stem
    addresses = (C.c_uint * len(ADDRESSES[build]))(*ADDRESSES[build])
    defs = ["T6_STORE", "_WIN64", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build == "t6zm_msstore":
        defs.append("T6_STORE_ZM")
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_configstrings_probe.cpp", tmp,
                           ["demo/demo_configstrings_store.cpp", "universal/q_shared.cpp"], defines=defs)
        lib.ConfigRun.argtypes = [C.c_void_p, C.c_void_p, C.c_bool, *([C.c_int] * 3), C.c_void_p]
        stack, copy, lower, sort, single = HOOKS[build]
        mem[stack] = 0xC3
        replay.set_pointer(mem, copy, C.cast(lib.ConfigCopy, C.c_void_p).value)
        replay.set_pointer(mem, lower, C.cast(lib.ConfigLower, C.c_void_p).value)
        replay.hook(mem, sort, C.cast(lib.ConfigSort, C.c_void_p).value)
        replay.hook(mem, single, C.cast(lib.ConfigSingle, C.c_void_p).value)
        a, b = (C.create_string_buffer(lib.ConfigSize()) for _ in range(2))
        n = 0
        for flags in range(256):
            for capacity in (65536, 0, 1, 2, 4, 13, 32, 512):
                n += 1
                args = (flags, capacity, (flags + n) % 8 if capacity else 0)
                lib.ConfigRun(mem.addr, addresses, True, *args, a)
                lib.ConfigRun(mem.addr, addresses, False, *args, b)
                if a.raw != b.raw:
                    offset = next(i for i, pair in enumerate(zip(a.raw, b.raw)) if pair[0] != pair[1])
                    raise AssertionError((args, offset, a.raw[offset:offset + 24].hex(), b.raw[offset:offset + 24].hex()))
        print(f"{build}: {n} config string messages and dvar traces identical")


if __name__ == "__main__":
    main(sys.argv[1])
