"""Compare the Store MP model and animation queries with their mapped originals."""
import ctypes as C
import sys

import replay

FUNCTIONS = [("t6mp_msstore", "1404A2A50", "DObjGetContents"),
             ("t6mp_msstore", "1404B0D00", "XModelGetLodOutDist"),
             ("t6mp_msstore", "1404AF740", "XModelPrecache"),
             ("t6mp_msstore", "1404A7670", "XAnimGetAnimDebugName")]


def main(exe):
    with replay.tempdir() as tmp, replay.map_image(exe) as mem:
        lib = replay.build("xanim_queries_probe.cpp", tmp, ["xanim/dobj_store.cpp", "xanim/xmodel_query_store.cpp",
                                                            "xanim/xanim_tree_store.cpp"])
        for rva, hook in [(0x2127B0, lib.Check), (0x212150, lib.Find), (0x472000, lib.Format)]:
            replay.hook(mem, rva, C.cast(hook, C.c_void_p).value)
        lib.RunQueries.argtypes = [C.c_void_p, C.c_uint]
        for seed in range(4096):
            failed = lib.RunQueries(replay.base_of(mem), seed)
            assert not failed, (FUNCTIONS[failed - 1][2], seed)


if __name__ == "__main__":
    main(sys.argv[1])
