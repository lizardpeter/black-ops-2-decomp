"""universal/dvar.cpp's Dvar_Reregister against the Store MP and ZM originals (native replay, replay.py)."""
import ctypes as C
import pathlib
import random
import struct
import sys

import replay

FUNCTIONS = [("t6mp_msstore", "14046BF10", "Dvar_Reregister"), ("t6zm_msstore", "14046CC00", "Dvar_Reregister")]
# RVAs: Dvar_Reregister, scrMemTreePub, dvar_cheats; then the callees the probe fakes, in DvarReregisterHook's order:
# SL_GetStringOfSize, FreeString, Dvar_ValueToString, Dvar_AssignResetStringValue, Dvar_MakeExplicitType,
# Dvar_SetVariant, Dvar_SetLatchedValue
ADDRESSES = {
    "t6mp_msstore": ([0x46BF10, 0x2275610, 0x41B24F0],
                     [0x50ABE0, 0x465C70, 0x46A6A0, 0x46A520, 0x46BBD0, 0x46B300, 0x46B150]),
    "t6zm_msstore": ([0x46CC00, 0x2273690, 0x41B0570],
                     [0x50BD70, 0x466960, 0x46B390, 0x46B210, 0x46C8C0, 0x46BFF0, 0x46BE40]),
}
FLAG_SETS = [0, 0x4000, 0x80, 0x4080, 0x20, 0x4020, 0xA0, 0x40A1, 0x1]


def state(rng):
    """A dvar_t's 0x68 bytes: strings marked as odd offsets (the probe turns them into pointers), or zero."""
    def text():
        return rng.choice([0, 1 | (rng.randrange(0x400) << 5)])
    s = bytearray(rng.getrandbits(8) for _ in range(0x68))
    struct.pack_into("<Q", s, 0, text())                                     # name
    struct.pack_into("<I", s, 0x14, rng.choice(FLAG_SETS) | (rng.getrandbits(32) & rng.choice([0, 0x0F0F0000])))
    struct.pack_into("<I", s, 0x18, rng.randrange(1, 13))                    # type
    for off in (0x20, 0x30, 0x40):                                           # current, latched, reset
        if rng.random() < 0.6:
            struct.pack_into("<Q", s, off, text())
    if rng.random() < 0.3:  # latched or reset sharing current's string
        struct.pack_into("<Q", s, rng.choice((0x30, 0x40)), struct.unpack_from("<Q", s, 0x20)[0])
    if rng.random() < 0.2:
        struct.pack_into("<Q", s, 0x40, struct.unpack_from("<Q", s, 0x30)[0])
    return bytes(s)


def main(exe):
    build = pathlib.Path(exe).stem
    rvas, hooks = ADDRESSES[build]
    with replay.tempdir() as tmp:
        lib = replay.build("dvar_reregister_probe.cpp", tmp, ["universal/dvar.cpp", "universal/com_memory.cpp"])
        lib.DvarReregisterHook.restype = C.c_void_p
        lib.DvarReregisterHook.argtypes = [C.c_uint]
        lib.DvarReregisterSize.restype = C.c_uint
        lib.DvarReregisterRun.argtypes = [C.c_void_p, C.c_void_p, C.c_char_p, C.c_char_p, C.c_int, C.c_uint,
                                          C.c_char_p, C.c_char_p, C.c_char_p, C.c_uint, C.c_uint, C.c_void_p]
        a, b = (C.create_string_buffer(lib.DvarReregisterSize()) for _ in range(2))
        rva = (C.c_uint64 * 3)(*rvas)
        rng = random.Random(0x46BF10)
        seen = set()
        with replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
            for i, at in enumerate(hooks):
                replay.hook(mem, at, lib.DvarReregisterHook(i))
            base = replay.base_of(mem)
            for n in range(16384):
                s = state(rng)
                name = rng.choice([b"cg_fov", b"r_vsync", b"", b"cg_fovScale"])
                type_ = rng.choice([struct.unpack_from("<I", s, 0x18)[0], rng.randrange(1, 13)])
                flags = rng.choice(FLAG_SETS) | (rng.getrandbits(32) & rng.choice([0, 0x00F00000]))
                value = bytes(rng.getrandbits(8) for _ in range(16))
                domain = bytes(rng.getrandbits(8) for _ in range(16))
                desc = rng.choice([None, b"", b"Field of view"])
                mod = rng.choice([0, 1, 1000])
                how = rng.getrandbits(3) | (rng.choice([0, 0x80, 0x4000, 0x20, 0xA5]) << 3) | (rng.getrandbits(1) << 20)
                args = (s, name, type_, flags, value, domain, desc, mod, how)
                lib.DvarReregisterRun(base, rva, *args, a)
                lib.DvarReregisterRun(None, None, *args, b)
                assert a.raw == b.raw, (n, args)
                old = struct.unpack_from("<I", s, 0x14)[0]
                stype = struct.unpack_from("<I", s, 0x18)[0]
                seen.add((bool(old & 0x4000), bool(flags & 0x4000), stype == 8, stype == type_, how & 7,
                          bool((old | flags) & 0x80), bool((old | flags) & 0x20)))
            print(f"{build} Dvar_Reregister: 16384 inputs identical ({len(seen)} branch combinations)", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
