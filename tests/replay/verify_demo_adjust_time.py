"""Replay clip time adjustments against each Store theater implementation, comparing the entire object."""
import ctypes as C
import pathlib
import random
import struct
import sys

import replay

FUNCTIONS = [("t6mp_msstore", "1405E5220", "Demo_AdjustTimeForEntityState"),
             ("t6zm_msstore", "1405E5130", "Demo_AdjustTimeForEntityState"),
             ("t6mp_msstore", "1405E4C60", "Demo_AdjustTimeForPlayerStateHudElement"),
             ("t6zm_msstore", "1405E4B70", "Demo_AdjustTimeForPlayerStateHudElement"),
             ("t6mp_msstore", "1405E5110", "Demo_AdjustTimeForPlayerState"),
             ("t6zm_msstore", "1405E5020", "Demo_AdjustTimeForPlayerState")]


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


def hud_cases(rng):
    for start in (0, 500, 749, 750, 751, 800, 899, 900, 901, 950, 990, 1000, 1001, 1250):
        for clip in (0, 10, 250, 2000):
            # With film time 1000 these cases span pending, fading and expired effects and both sides of
            # shifted birth zero. All five transitions begin together, but each type consults different ones.
            elem = bytearray(rng.randbytes(0x7C))
            for offset in (0x14, 0x20, 0x24, 0x30, 0x34, 0x48):
                struct.pack_into("<i", elem, offset, start)
            for offset in (0x52, 0x54, 0x60, 0x62):
                struct.pack_into("<h", elem, offset, 100)
            struct.pack_into("<HH", elem, 0x68, 100, 150)
            yield 1000, clip, elem
    for _ in range(256):
        time, clip = struct.unpack("<ii", rng.randbytes(8))
        yield time, clip, bytearray(rng.randbytes(0x7C))


def check_hud(lib, original):
    lib.AdjustHud.argtypes = [C.c_void_p, C.c_int, C.c_int, C.c_int, C.c_void_p]
    lib.AdjustHud.restype = None
    rng = random.Random(0x5E4C60)
    for time, clip, elem in hud_cases(rng):
        for kind in (*range(17), 255):
            elem[0x70] = kind
            index = rng.randrange(31)
            a, b = (C.create_string_buffer(bytes(elem), len(elem)) for _ in range(2))
            lib.AdjustHud(original, time, clip, index, a)
            lib.AdjustHud(None, time, clip, index, b)
            assert a.raw == b.raw, (time, clip, kind, next(i for i, (x, y) in enumerate(zip(a.raw, b.raw)) if x != y))
            if time == 1000 and clip == 10:
                if kind == 1 and struct.unpack_from("<i", elem, 0x14)[0] == 1001:
                    assert struct.unpack_from("<i", a.raw, 0x14)[0] == 0  # B0803
                if kind == 2 and struct.unpack_from("<i", elem, 0x48)[0] == 950:
                    assert struct.unpack_from("<H", a.raw, 0x68)[0] == 65536 - 40  # B0804


def check_players(lib, original):
    lib.AdjustPlayer.argtypes = [C.c_void_p, C.c_int, C.c_int, C.c_void_p]
    lib.AdjustPlayer.restype = None
    rng = random.Random(0x5E5110)
    for i in range(300):
        ps = bytearray(rng.randbytes(0x2A08))
        for j in range(62):
            ps[0xBFC + j * 0x7C + 0x70] = (i + j) % 17
        if i < 120:
            time, clip = 1000, (i % 4) * 10
            struct.pack_into("<ii", ps, 0x590, (0, 999, 1000, 1001, 960, 810)[i // 4 % 6], (i // 24) * 25)
        else:
            time, clip = struct.unpack("<ii", rng.randbytes(8))
        a, b = (C.create_string_buffer(bytes(ps), len(ps)) for _ in range(2))
        lib.AdjustPlayer(original, time, clip, a)
        lib.AdjustPlayer(None, time, clip, b)
        assert a.raw == b.raw, (i, time, clip, next(j for j, (x, y) in enumerate(zip(a.raw, b.raw)) if x != y))


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_adjust_time_probe.cpp", tmp, ["demo/demo_adjust_time.cpp"],
                           defines=("T6_STORE", "_WIN64", "__int64=long long"))
        entries = {name: int(va, 16) for b, va, name in FUNCTIONS if b == build}
        check_entities(lib, entries["Demo_AdjustTimeForEntityState"])
        check_hud(lib, entries["Demo_AdjustTimeForPlayerStateHudElement"])
        check_players(lib, entries["Demo_AdjustTimeForPlayerState"])


if __name__ == "__main__":
    main(sys.argv[1])
