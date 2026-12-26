"""Replay clip time adjustments against each Store theater implementation, comparing the entire object."""
import ctypes as C
import pathlib
import random
import struct
import sys

import replay

FUNCTIONS = [("t6mp_msstore", "1405E5220", "Demo_AdjustTimeForEntityState"),
             ("t6zm_msstore", "1405E5130", "Demo_AdjustTimeForEntityState")]


def check_entities(lib, original):
    lib.AdjustEntity.argtypes = [C.c_void_p, C.c_int, C.c_int, C.c_void_p]
    lib.AdjustEntity.restype = None
    rng = random.Random(0x5E5220)
    # A zero start is a sentinel. At and before the clip boundary, exercise expiry on both sides of the end,
    # a zero duration (B0800), rounding in (elapsed / duration) * duration and signed time wrap.
    times = [(1000, 10, start, duration) for start in (0, 1, 950, 989, 990, 991, 1000, 1200)
             for duration in (-1, 0, 10, 11, 12, 50, 51, 100, 1001)]
    times.extend([(1000, 0, 1000, 0), (1000, 0, 987, 22), (0x7FFFFFFF, 1, -1, 1000)])
    times.extend(tuple(rng.randint(-2**31, 2**31 - 1) for _ in range(4)) for _ in range(512))
    for i, (time, clip, start, duration) in enumerate(times):
        for kind in (0, 1, 4, 6, 0xFFFF):
            state = bytearray(rng.randbytes(0xF8))
            struct.pack_into("<H", state, 0xD8, kind)
            struct.pack_into("<ii", state, 0x10, start, duration)
            struct.pack_into("<ii", state, 0x34, *times[-1 - i][2:])
            struct.pack_into("<i", state, 0x80, start)
            struct.pack_into("<i", state, 0x54, start)
            struct.pack_into("<i", state, 0x5C, duration)
            a, b = (C.create_string_buffer(bytes(state), len(state)) for _ in range(2))
            lib.AdjustEntity(original, time, clip, a)
            lib.AdjustEntity(None, time, clip, b)
            assert a.raw == b.raw, (kind, time, clip, start, duration)
            if time == start == 1000 and clip == duration == 0:
                assert struct.unpack_from("<i", a.raw, 0x10)[0] == -2**31  # B0800


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_adjust_time_probe.cpp", tmp, ["demo/demo_adjust_time.cpp"],
                           defines=("T6_STORE", "_WIN64", "__int64=long long"))
        entity, = [int(va, 16) for b, va, _ in FUNCTIONS if b == build]
        check_entities(lib, entity)


if __name__ == "__main__":
    main(sys.argv[1])
