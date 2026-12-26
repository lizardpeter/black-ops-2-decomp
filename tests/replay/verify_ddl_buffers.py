"""Replay the Store MP stats buffer API with actual bit I/O, version selection and header conversions."""
import ctypes as C
import sys

import replay

FUNCTIONS = [("t6mp_msstore", va, name) for va, name in (
    ("14051E680", "DDL_LoadAssetWithVersion"),
    ("14051E6F0", "DDL_FixBufferVersion"),
    ("14051E810", "DDL_ValidateHeader"),
    ("14051EA00", "DDL_AssociateBufferNonDestructive"),
    ("14051EB10", "DDL_AssociateBuffer"),
    ("14051EBA0", "DDL_ResetAndAssociateBuffer"),
    ("14051EC60", "DDL_BitwiseCopy"),
    ("14051F240", "DDL_AreStateValuesSame"),
)]


def main(exe):
    with replay.tempdir() as tmp, replay.map_image(exe) as mem:
        lib = replay.build("ddl_buffers_probe.cpp", tmp, ["ddl/ddl_buffers_store.cpp", "ddl/ddl_lookup_store.cpp",
                                                          "ddl/ddl_buffer.cpp", "universal/mem_largelocal.cpp"])
        lib.DDLRun.argtypes = [C.c_void_p, C.c_uint, C.c_uint, C.c_void_p]
        a, b = (C.create_string_buffer(lib.DDLSize()) for _ in range(2))
        for rva, fn in [(0x212150, lib.Find), (0x520970, lib.Traverse), (0x39AEB0, lib.Error),
                        (0x870A4E, lib.Clear), (0x870AA2, lib.Copy)]:
            replay.hook(mem, rva, C.cast(fn, C.c_void_p).value)
        for rva, fn in [(0x8A7DC0, lib.Parse), (0x8A7BA0, lib.Clock)]:
            replay.set_pointer(mem, rva, C.cast(fn, C.c_void_p).value)
        assert lib.DDLThread(1) == 0
        try:
            for _, va, name in FUNCTIONS:
                rva = int(va, 16) - mem.addr
                for seed in range(4096):
                    lib.DDLRun(mem.addr, rva, seed, a)
                    lib.DDLRun(None, rva, seed, b)
                    assert a.raw == b.raw, (name, seed, next(i for i in range(len(a)) if a[i] != b[i]))
                print(f"{name}: 4096 inputs identical", flush=True)
        finally:
            assert lib.DDLThread(0) == 0


if __name__ == "__main__":
    main(sys.argv[1])
