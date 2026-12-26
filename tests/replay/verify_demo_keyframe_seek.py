"""Store theater seek decisions at clip, player connection and whole-second boundaries."""
import ctypes as C
import pathlib
import random
import sys

import replay

# Back and forward entry, demo, cl_maxLocalClients, clients, demo_client, com_codeTimeScale,
# Demo_IsPaused and Demo_SwitchPlayerInternal.
ADDRESSES = {
    "t6mp_msstore": (0x5E0F10, 0x5E1280, 0x25A3280, 0xE5CA9C, 0xE61BF8, 0x25A3240, 0x3F81E28, 0x5E0880, 0x5E0B00),
    "t6zm_msstore": (0x5E0670, 0x5E09E0, 0x25A1300, 0xE5AB1C, 0xE5FC78, 0x25A12C0, 0x3F7FEA8, 0x5DFFE0, 0x5E0260),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", "Demo_GetKeyFrameForJump" + direction)
             for build, rvas in ADDRESSES.items() for direction, rva in zip(("Back", "Forward"), rvas)]


def main(exe):
    build = pathlib.Path(exe).stem
    rvas = ADDRESSES[build]
    addresses = (C.c_uint * len(rvas))(*rvas)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_keyframe_seek_probe.cpp", tmp,
                           ["demo/demo_keyframe_seek_store.cpp", "demo/demo_common.cpp", "universal/dvar.cpp"],
                           defines=("T6_STORE", "_WIN64"))
        lib.SeekRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), *([C.c_int] * 6), C.c_float,
                                C.c_int, C.c_int, C.POINTER(C.c_int), C.POINTER(C.c_int)]
        for rva, fn in zip(rvas[7:], (lib.SeekPause, lib.SeekSwitch)):
            replay.hook(mem, rva, C.cast(fn, C.c_void_p).value)
        a, b = (C.c_int * 6)(), (C.c_int * 6)()
        rng = random.Random(0x5E0F10)
        scales = (0.25, 1.0, 2.0, 2.0001, 3.0, float("nan"))
        for n in range(16384):
            flags = rng.randrange(32) | (rng.choice([0, 3, 4, 4, 5]) << 5)
            server = rng.choice([0, 1000, 1500, 2500, 5000, 11000, 22000])
            clip = rng.randrange(30000)
            connect = rng.choice([0, 1000, server - 1, server, server + 1, 7500])
            disconnect = rng.choice([server - 1, server, server + 1, 9000, 30000])
            target = rng.choice([-1, -1, 0, 0, 1, 999, 1000, connect, disconnect, server, rng.randrange(31000)])
            scale = rng.choice(scales)
            current = rng.choice([0, 1, 249, rng.randrange(250)])
            times = (C.c_int * 250)(*([-1] * 250))
            for i in range(rng.randrange(12)):
                idx = rng.choice([0, 1, 249, (current - 1) % 250, rng.randrange(250)])
                times[idx] = rng.choice([0, 1, 999, 1000, 2000, connect, disconnect, server, target + 700,
                                         target + 701, rng.randrange(30000)])
            times[current] = rng.choice([-1, 0, 1, target, 30000, rng.randrange(30000)])
            for forward in (0, 1):
                args = (forward, flags, current, server, clip, target, scale, connect, disconnect)
                lib.SeekRun(replay.base_of(mem), addresses, *args, times, a)
                lib.SeekRun(None, addresses, *args, times, b)
                assert list(a) == list(b), (n, args, list(a), list(b))
        print(f"{build}: 16384 seeks per direction identical including pause checks and player switches")


if __name__ == "__main__":
    main(sys.argv[1])
