"""clientscript/cscr_variable.cpp's Store Scr_InitVariables against the Store MP and ZM originals (native replay,
replay.py), for both script instances: the same pools at the same offsets, byte for byte, and the same globals. It
also pins the original's child free list at 65535 entries of the 262143 it marks free (bugs.tsv B0140)."""
import ctypes as C
import pathlib
import sys

import replay

FUNCTIONS = [("t6mp_msstore", "14050C200", "Scr_InitVariables"), ("t6zm_msstore", "14050D390", "Scr_InitVariables")]
# RVAs: Scr_InitVariables, Scr_AllocVariablePool (hooked), gScrVarGlob, gScrVarPub, memset's import slot
ADDRESSES = {"t6mp_msstore": (0x50C200, 0x50C180, 0x2483A00, 0x2483E00, 0x8A79E0),
             "t6zm_msstore": (0x50D390, 0x50D310, 0x2481A80, 0x2481E80, 0x8A59E0)}


class Result(C.Structure):
    _fields_ = [("offsets", C.c_uint64 * 6), ("arenaHash", C.c_uint64), ("globalsHash", C.c_uint64),
                ("freeChildren", C.c_uint32), ("freeObjects", C.c_uint32), ("lastChild", C.c_uint32),
                ("pad", C.c_uint32)]


def main(exe):
    build = pathlib.Path(exe).stem
    init, alloc, glob, pub, memset_iat = ADDRESSES[build]
    with replay.tempdir() as tmp:
        lib = replay.build("cscr_variable_probe.cpp", tmp, ["clientscript/cscr_variable_store.cpp"])
        lib.ScrInitVariablesRun.argtypes = [C.c_void_p, C.c_uint64, C.c_uint64, C.c_uint64, C.c_int,
                                            C.POINTER(Result)]
        with replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
            replay.hook(mem, alloc, C.cast(lib.ScrVariablePoolHook, C.c_void_p).value)
            replay.set_pointer(mem, memset_iat, C.cast(lib.ScrMemsetHook, C.c_void_p).value)
            base = replay.base_of(mem)
            for inst in (0, 1):
                a, b = Result(), Result()
                lib.ScrInitVariablesRun(base, init, glob, pub, inst, C.byref(a))
                lib.ScrInitVariablesRun(None, init, glob, pub, inst, C.byref(b))
                assert bytes(a) == bytes(b), (inst, list(a.offsets), list(b.offsets), hex(a.arenaHash),
                                              hex(b.arenaHash), hex(a.globalsHash), hex(b.globalsHash),
                                              a.freeChildren, b.freeChildren)
                # B0140: the child list ends at 0xFFFF; the 0x30000 entries above it are never reached
                assert (a.freeChildren, a.lastChild, a.freeObjects) == (0xFFFF, 0xFFFF, 0x7FFF), \
                    (a.freeChildren, a.lastChild, a.freeObjects)
                print(f"Scr_InitVariables instance {inst}: identical; {a.freeChildren} free children, "
                      f"{a.freeObjects} free objects", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
