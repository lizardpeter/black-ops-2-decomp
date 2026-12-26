"""Script memory tree against Store MP and ZM. Exercise score-based displacement, root and arbitrary
removal, class boundaries, splitting, merging in shuffled order, and both allocator errors."""
import ctypes as C
import pathlib
import random
import sys

import replay

NAMES = ["MT_AddMemoryNode", "MT_RemoveMemoryNode", "MT_RemoveHeadMemoryNode", "MT_GetSize",
         "MT_AllocIndex", "MT_FreeIndex", "MT_Free"]
# Entry points, gScrMemTreeGlob, critical section, enter/leave imports and allocation error.
RVAS = {
    "t6mp_msstore": (0x505450, 0x505630, 0x505820, 0x505A80, 0x505AF0, 0x505BC0, 0x505C40, 0x2275680,
                     0x41FB880, 0x8A72F0, 0x8A72F8, 0x5059C0),
    "t6zm_msstore": (0x5065E0, 0x5067C0, 0x5069B0, 0x506C10, 0x506C80, 0x506D50, 0x506DD0, 0x2273700,
                     0x41F9900, 0x8A52F0, 0x8A52F8, 0x506B50),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_memorytree_probe.cpp", tmp, ["clientscript/cscr_memorytree_store.cpp"])
        base = replay.base_of(mem)
        rvas = (C.c_uint * 12)(*RVAS[build])
        replay.set_pointer(mem, rvas[9], C.cast(lib.EnterHook, C.c_void_p).value)
        replay.set_pointer(mem, rvas[10], C.cast(lib.LeaveHook, C.c_void_p).value)
        replay.hook(mem, rvas[11], C.cast(lib.ErrorHook, C.c_void_p).value)
        lib.TreeInit.argtypes = [C.c_void_p, C.c_void_p, C.c_bool]
        lib.TreeInit.restype = None
        lib.TreeStep.argtypes = [C.c_void_p, C.c_int, C.c_int, C.c_int, C.c_void_p]
        lib.TreeStep.restype = C.c_int

        def step(op, index, size):
            calls = (C.c_uint * 10)()
            difference = lib.TreeStep(base + rvas[op], op, index, size, calls)
            assert not difference and calls[:5] == calls[5:], (NAMES[op], index, size, list(calls), difference)
            return calls[:5]

        rng = random.Random(4487)
        lib.TreeInit(base, rvas, False)
        assert step(4, 0, 16) == [0, 31, 31, 1, 31]
        for n in (1, 23, 24, 25, 47, 48, 49, 96, 97, 6144, 6145, 65535):
            assert step(3, 0, n)[0] == ((n - 1) // 24).bit_length()
        assert step(3, 0, 65536)[3] == 2
        ids = rng.sample(range(1, 65536), 80)
        for i in ids:
            step(0, i, 0)
        rng.shuffle(ids)
        for i in ids[:40]:
            assert step(1, i, 0)[0] == 1
            assert step(1, i, 0)[0] == 0
        assert {step(2, 0, 0)[0] for _ in range(40)} == set(ids[40:])

        lib.TreeInit(base, rvas, True)
        blocks = []
        for size in [16] * 37 + [72, 128, 25, 1024, 6145, 65535, 240, 40, 48] * 3:
            index = step(4, 0, size)[0]
            assert index
            blocks.append((index, size))
        rng.shuffle(blocks)
        for i, (index, size) in enumerate(blocks):
            step(5 + i % 2, index, size)
        for level in range(16):
            assert step(2, 0, level)[0] == 1 << level
        print(f"{build} script memory tree identical through insertion, split, release and merge")


if __name__ == "__main__":
    main(sys.argv[1])
