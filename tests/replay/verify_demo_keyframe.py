"""Demo_ShouldGenerateKeyFrameSnapshot against each Store theater executable."""
import ctypes as C
import itertools
import pathlib
import sys

import replay

# Entry, demo, cgArray, demo_keyframerate, Demo_IsEnabled, atoi import slot.
ADDRESSES = {
    "t6mp_msstore": (0x5E4730, 0x25A3280, 0xE53A20, 0x2656548, 0x5D9D10, 0x8A7DC0),
    "t6zm_msstore": (0x5E4640, 0x25A1300, 0xE51AA0, 0x26545C8, 0x5D9380, 0x8A5DC0),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "Demo_ShouldGenerateKeyFrameSnapshot")
             for build, rvas in ADDRESSES.items()]


def cases():
    # All combinations of enabled, initialized, buffer present, cgArray, nextSnap and forceKeyframe.
    for flags, state, mode, last in itertools.product(range(64), range(3), (0, 1, 2, 3), (-1, 0, 10000)):
        yield flags, state, mode, last, 10000, 6, 2, b""

    # Thresholds on both sides of zero, clock wrap, and every branch of the inlined Dvar_GetInt.
    rates = [(0, 0, b""), (1, 0, b""), (1, 1, b""), (2, 29, b""), (2, -29, b""),
             (6, 2, b""), (6, -2, b""), (7, 1, b""), (8, 0, b"  +2sec"), (8, 0, b"-1")]
    for last, whole, offset, rate in itertools.product((0, 1234, -2147483648, 2147483647),
                                                        range(-3, 4), (-1, 0, 1), rates):
        yield 31, 2, 2, last, C.c_int(last + whole * 1000 + offset).value, *rate


def main(exe):
    build = pathlib.Path(exe).stem
    rvas = ADDRESSES[build]
    addresses = (C.c_uint * len(rvas))(*rvas)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_keyframe_probe.cpp", tmp,
                           ["demo/demo_keyframe_store.cpp", "demo/demo_common.cpp", "universal/dvar.cpp"],
                           defines=("T6_STORE", "_WIN64"))
        lib.KeyframeRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), *([C.c_int] * 7), C.c_char_p]
        replay.hook(mem, rvas[4], C.cast(lib.KeyframeEnabled, C.c_void_p).value)
        replay.set_pointer(mem, rvas[5], C.cast(lib.KeyframeAtoi, C.c_void_p).value)
        for n, args in enumerate(cases(), 1):
            original = lib.KeyframeRun(replay.base_of(mem), addresses, *args)
            recovered = lib.KeyframeRun(None, addresses, *args)
            assert original == recovered, (args, original, recovered)
        print(f"{build}: {n} keyframe decisions and Demo_IsEnabled call counts identical")


if __name__ == "__main__":
    main(sys.argv[1])
