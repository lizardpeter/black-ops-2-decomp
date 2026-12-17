"""P0048 (B0140): Scr_InitVariables links the whole child variable pool (Store MP and ZM, natively).

Natively, as tests/replay does (the pools are 9 MB, too big to emulate usefully), with the enhanced source built for
the host beside the mapped original exe (script_variables_probe.cpp):
- for both script instances, the enhanced function leaves the same pools at the same places, byte for byte, except
  the child entries' free-list links, and its free list holds all 262143 entries (the original's 65535);
- the original's own GetNewVariableIndexInternal3, AllocChildVariable and child free path, run over the enhanced
  pools, hand out all 262143 children once each (196608 of them above 0xFFFF), take them all back, and hand them
  out again.
"""
import ctypes as C
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests" / "replay"))
import replay  # noqa: E402

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0048"
CHILDREN = 0x40000 - 1
# RVAs: Scr_InitVariables, gScrVarGlob, gScrVarPub, lastAllocations, GetNewVariableIndexInternal3, the child free
# path; hooked: Scr_AllocVariablePool, memset's import slot, RemoveRefToValue
ADDRESSES = {"t6mp_msstore": ((0x50C200, 0x2483A00, 0x2483E00, 0x449E9B8, 0x50C5D0, 0x50CA40),
                              (0x50C180, 0x8A79E0, 0x129B10)),
             "t6zm_msstore": ((0x50D390, 0x2481A80, 0x2481E80, 0x449CA48, 0x50D760, 0x50DBD0),
                              (0x50D310, 0x8A59E0, 0x12C440))}


class Rvas(C.Structure):
    _fields_ = [(n, C.c_uint64) for n in ("init", "glob", "pub", "lastAllocations", "getNew", "freeChild")]


class Compare(C.Structure):
    _fields_ = [(n, C.c_uint32) for n in ("otherBytes", "linkBytes", "freeChildren", "lastChild", "headPrev")]


class Stress(C.Structure):
    _fields_ = [(n, C.c_uint32) for n in ("allocated", "distinct", "above16Bits", "reallocated", "reallocDistinct",
                                          "freeAfter")]


def run(build, body):
    rvas, (alloc, memset_iat, remove_ref) = ADDRESSES[build]
    exe = ROOT / "originals" / f"{build}.exe"
    with replay.tempdir() as tmp:
        lib = replay.build("../enhanced/script_variables_probe.cpp", tmp,
                           ["../enhanced/clientscript/cscr_variable_store.cpp"])
        with replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
            replay.hook(mem, alloc, C.cast(lib.ScrVariablePoolHook, C.c_void_p).value)
            replay.set_pointer(mem, memset_iat, C.cast(lib.ScrMemsetHook, C.c_void_p).value)
            replay.hook(mem, remove_ref, C.cast(lib.ScrRemoveRefHook, C.c_void_p).value)
            body(lib, replay.base_of(mem), Rvas(*rvas))


def check_same_pools_whole_list(ctx):
    def body(lib, base, rvas):
        lib.ScrCompareInit.argtypes = [C.c_void_p, C.POINTER(Rvas), C.c_int, C.POINTER(Compare)]
        for inst in (0, 1):
            c = Compare()
            lib.ScrCompareInit(base, C.byref(rvas), inst, C.byref(c))
            assert c.otherBytes == 0, (inst, c.otherBytes)
            assert c.linkBytes > 0, inst
            assert (c.freeChildren, c.lastChild, c.headPrev) == (CHILDREN, CHILDREN, CHILDREN), \
                (inst, c.freeChildren, c.lastChild, c.headPrev)
    run(ctx.build, body)


def check_original_code_uses_every_child(ctx):
    def body(lib, base, rvas):
        lib.ScrStress.argtypes = [C.c_void_p, C.POINTER(Rvas), C.c_int, C.POINTER(Stress)]
        for inst in (0, 1):
            s = Stress()
            lib.ScrStress(base, C.byref(rvas), inst, C.byref(s))
            got = (s.allocated, s.distinct, s.above16Bits, s.reallocated, s.reallocDistinct, s.freeAfter)
            assert got == (CHILDREN, CHILDREN, CHILDREN - 0xFFFF, CHILDREN, CHILDREN, CHILDREN), (inst, got)
    run(ctx.build, body)


CHECKS = [check_same_pools_whole_list, check_original_code_uses_every_child]
