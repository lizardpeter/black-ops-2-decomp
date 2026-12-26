"""Store remote task status, reply lifetimes and bandwidth results, including the 32-bit bit-count wrap."""
import ctypes as C
import random
import struct
import sys
from pathlib import Path

import replay

NAMES = ["bdRemoteTask_getErrorCode", "bdRemoteTask_getNumResults", "bdRemoteTask_getTotalNumResults",
         "bdRemoteTask_getTransactionID", "bdRemoteTask_getStatus", "bdBandwidthTestClient_getErrorCode",
         "bdBandwidthTestClient_getStatus", "bdBandwidthTestClient_getUploadResults", "bdBandwidthTestResults_getBandwidth"]
RVAS = {
    "t6mp_msstore": [0x7EBC60, 0x7EBC70, 0x7EBD40, 0x7EBD50, 0x7EBC80, 0x800B60, 0x800B70, 0x7D3D70, 0x803070],
    "t6zm_msstore": [0x7E97A0, 0x7E97B0, 0x7E9880, 0x7E9890, 0x7E97C0, 0x7FE6A0, 0x7FE6B0, 0x7D18B0, 0x800BB0],
}
HOOKS = {"t6mp_msstore": (0x80FEF0, 0x7D0300), "t6zm_msstore": (0x80D9E0, 0x7CDE40)}
FUNCTIONS = [(b, f"{0x140000000 + r:X}", name) for b, rvas in RVAS.items() for r, name in zip(rvas, NAMES, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + (["T6_STORE_ZM"] if build == "t6zm_msstore" else [])
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("bd_task_results_probe.cpp", tmp, ["demonware/bd_task_results.cpp"], defines)
        lib.LogHook.restype = C.c_void_p
        lib.RunTaskResults.argtypes = [C.c_void_p, C.c_void_p, C.c_uint, C.c_uint, C.c_float, C.c_float, C.c_void_p]
        lib.RunTaskResults.restype = None
        clock, log = HOOKS[build]
        replay.hook(mem, clock, C.cast(lib.ClockOriginal, C.c_void_p).value)
        replay.hook(mem, log, lib.LogHook())
        funcs = (C.c_void_p * len(NAMES))(*(replay.base_of(mem) + r for r in RVAS[build]))
        a, b = (C.create_string_buffer(lib.ResultSize()) for _ in range(2))
        rng = random.Random(0x7EBC80)
        for n in range(8192):
            data = bytearray(rng.randbytes(0x60 + 0xAC))
            if n % 3:
                size = rng.choice((0, 1, 0x1FFFFFFF, 0x20000000, 0xFFFFFFFF))
                ms = rng.choice((0, 1, 2, 1000, 0xFFFFFFFF))
                struct.pack_into("<II", data, 0x60 + 0x80, size, ms)
            timeout, now = rng.choices((-1, 0, 1, 2.5, 30, float("nan")), k=2)
            args = bytes(data), rng.choice((0, 1, 1, 1, 2, 3, 4, 5)), rng.randrange(4), timeout, now
            lib.RunTaskResults(funcs, *args, a)
            lib.RunTaskResults(None, *args, b)
            assert a.raw == b.raw, (n, args[1:], a.raw, b.raw)


if __name__ == "__main__":
    main(sys.argv[1])
