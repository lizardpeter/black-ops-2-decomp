"""universal/dvar.cpp's Dvar_RegisterNew against the Store MP and ZM originals (native replay, replay.py)."""
import ctypes as C
import random
import pathlib
import sys

import replay

FUNCTIONS = [("t6mp_msstore", "14046C1A0", "Dvar_RegisterNew"), ("t6zm_msstore", "14046CE90", "Dvar_RegisterNew")]
# RVAs: g_dvarCritSect, s_dvarPool, s_sortedDvars, s_dvarHashTable, g_dvarCount, s_areDvarsSorted, scrMemTreePub,
# Dvar_RegisterNew; then SL_GetStringOfSize, Com_Error, Sleep's and tolower's import slots
ADDRESSES = {
    "t6mp_msstore": ([0x413FEE0, 0x4147EF0, 0x413FEF0, 0x41B04F0, 0x2161680, 0x4129C3F, 0x2275610, 0x46C1A0],
                     0x50ABE0, 0x39AEB0, 0x8A71C0, 0x8A8298),
    "t6zm_msstore": ([0x413DF60, 0x4145F70, 0x413DF70, 0x41AE570, 0x215F700, 0x4127CBF, 0x2273690, 0x46CE90],
                     0x50BD70, 0x39B150, 0x8A51C0, 0x8A6298),
}
NAMES = [b"cg_fovScale", b"r_vsync", b"CG_FOV", b"", b"x", b"\xc4ndern_\x80", b"com_maxfps"]
DESCS = [b"", b"Field of view scale"]


def main(exe):
    build = pathlib.Path(exe).stem
    globals_, sl, com_error, sleep_iat, tolower_iat = ADDRESSES[build]
    with replay.tempdir() as tmp:
        lib = replay.build("dvar_register_new_probe.cpp", tmp, ["universal/dvar.cpp", "universal/com_memory.cpp"])
        lib.DvarNewHook.restype = C.c_void_p
        lib.DvarNewHook.argtypes = [C.c_uint]
        lib.DvarNewSize.restype = C.c_uint
        lib.DvarNewAddresses((C.c_uint64 * 8)(*globals_))
        lib.DvarNewRun.argtypes = [C.c_void_p, C.c_uint, C.c_int, C.c_char_p, C.c_int, C.c_uint, C.c_char_p,
                                   C.c_char_p, C.c_char_p, C.c_uint, C.c_int, C.c_int, C.c_int, C.c_void_p]
        a, b = (C.create_string_buffer(lib.DvarNewSize()) for _ in range(2))
        rng = random.Random(0x46C1A0)
        seen = set()
        with replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
            replay.hook(mem, sl, lib.DvarNewHook(0))
            replay.hook(mem, com_error, lib.DvarNewHook(1))
            replay.set_pointer(mem, sleep_iat, lib.DvarNewHook(2))
            replay.set_pointer(mem, tolower_iat, lib.DvarNewHook(3))
            base = replay.base_of(mem)
            for n in range(8192):
                seed = rng.getrandbits(32)
                count = rng.choice([0, 1, 7, 0x3FF, 0xFFE, 0xFFF, 0x1000, 0x1001, rng.randrange(0x1000)])
                name = rng.choice(NAMES + [None])
                type_ = rng.randrange(0, 14)
                flags = rng.choice([0, 0x4000, 0x80, 0x4080, rng.getrandbits(32)])
                if name is None and (flags & 0x4000):
                    flags &= ~0x4000  # the original's CopyString would read address zero, as ours would
                value = bytes(rng.getrandbits(8) for _ in range(16))
                domain = bytes(rng.getrandbits(8) for _ in range(16))
                desc = rng.choice(DESCS + [None])
                mod = rng.choice([0, 1, 3, 1000])
                prev = rng.choice([-1, 0, 5, 0xFFF])
                # Com_Error(ERR_FATAL) never returns in the game; the original doesn't assume so and would go on
                # to write one past the end of its arrays, which depends on the globals' layout
                jump = 1 if count >= 0x1000 else 0
                readers = rng.choice([0, 0, 1, 3])  # Sleep(0) lets one go each time
                args = (seed, count, name, type_, flags, value, domain, desc, mod, prev, jump, readers)
                lib.DvarNewRun(base, *args, a)
                lib.DvarNewRun(None, *args, b)
                assert a.raw == b.raw, (n, args)
                seen.add((readers > 0, type_, bool(flags & 0x4000), count >= 0x1000, jump, mod == 0))
            print(f"{build} Dvar_RegisterNew: 8192 inputs identical ({len(seen)} type/flag/limit combinations)", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
