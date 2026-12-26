"""Store script stack archive and restore including multiple child frames and wide local indices."""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ["VM_ArchiveStack", "Scr_AddLocalVars", "VM_UnarchiveStack"]
# Functions, gScrVarGlob, gScrVmPub, gFs, node pool and pointer table, helper hooks and IAT slots.
RVAS = {
    "t6mp_msstore": (0x51A0D0, 0x51A260, 0x51A2F0, 0x2483A00, 0x2483EF0, 0x24239A0, 0x2275680, 0x2EFEE08,
                     0x505AF0, 0x505BC0, 0x465D00, 0x8A7698, 0x8A76C0),
    "t6zm_msstore": (0x51B260, 0x51B3F0, 0x51B480, 0x2481A80, 0x2481F70, 0x2421A20, 0x2273700, 0x2EFCE88,
                     0x506C80, 0x506D50, 0x4669F0, 0x8A5698, 0x8A56C0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for name, rva in zip(NAMES, rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("cscr_vm_archive_probe.cpp", tmp, ["clientscript/cscr_vm_archive_store.cpp"])
        rvas = (C.c_uint * 13)(*RVAS[build])
        for address, name in zip(rvas[8:], ("Alloc", "Free", "Index")):
            replay.hook(mem, address, C.cast(getattr(lib, name + "Hook"), C.c_void_p).value)
        for address, hook in zip(rvas[11:], (lib.LockHook, lib.UnlockHook)):
            replay.set_pointer(mem, address, C.cast(hook, C.c_void_p).value)
        lib.ArchiveRun.argtypes = [C.c_void_p] * 2 + [C.c_int] * 5 + [C.c_void_p]
        lib.ArchiveRun.restype = None

        def check(*args):
            a, b = (C.c_uint * 256)(), (C.c_uint * 256)()
            lib.ArchiveRun(replay.base_of(mem), rvas, *args, a)
            lib.ArchiveRun(None, rvas, *args, b)
            assert bytes(a) == bytes(b), (args, [(j, x, y) for j, (x, y) in enumerate(zip(a, b)) if x != y][:8])

        for inst in range(2):
            for count in (0, 1, 3):
                check(inst, 0, 0, count, 1)
                for size, mask in ((0, 0), (1, 0), (1, 1), (8, 0), (8, 0x85), (12, 0xA52)):
                    check(inst, size, mask, count, 0)
        print(f"{build} packed script stacks, locals and restored frame chains identical")


if __name__ == "__main__":
    main(sys.argv[1])
