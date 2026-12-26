"""Store keyframe metadata, buffer wrap, bookmark state and overlap invalidation."""
import ctypes as C
import itertools
import pathlib
import sys

import replay

# Demo_WriteKeyFrameInformation, demo, cl_maxLocalClients, clients, clientConnections, memcpy.
ADDRESSES = {
    "t6mp_msstore": (0x5E4960, 0x25A3280, 0xE5CA9C, 0xE61BF8, 0xE5CB18, 0x8A7A60),
    "t6zm_msstore": (0x5E4870, 0x25A1300, 0xE5AB1C, 0xE5FC78, 0xE5AB98, 0x8A5A60),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "Demo_WriteKeyFrameInformation")
             for build, rvas in ADDRESSES.items()]


def main(exe):
    build = pathlib.Path(exe).stem
    rvas = ADDRESSES[build]
    addresses = (C.c_uint * len(rvas))(*rvas)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_keyframe_index_probe.cpp", tmp,
                           ["demo/demo_keyframe_index_store.cpp", "demo/demo_common.cpp"],
                           defines=("T6_STORE", "_WIN64"))
        lib.IndexRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), *([C.c_int] * 5), C.c_void_p]
        replay.set_pointer(mem, rvas[5], C.cast(lib.IndexCopy, C.c_void_p).value)
        a, b = (C.create_string_buffer(lib.IndexSize()) for _ in range(2))
        n = 0
        for index, size, flags in itertools.product((-1, 0, 111, 248, 249), (0, 1, 2, 31, 1024, 65536), range(16)):
            for cursor in (0, 1, 0x100000, 0x500000 - size, min(0x500000, 0x500001 - size), 0x500000):
                n += 1
                args = (index, cursor, size, flags, n)
                lib.IndexRun(replay.base_of(mem), addresses, *args, a)
                lib.IndexRun(None, addresses, *args, b)
                if a.raw != b.raw:
                    offset = next(i for i, pair in enumerate(zip(a.raw, b.raw)) if pair[0] != pair[1])
                    raise AssertionError((args, offset, a.raw[offset:offset + 12], b.raw[offset:offset + 12]))
        print(f"{build}: {n} keyframe writes identical, 250 entries compared per write")


if __name__ == "__main__":
    main(sys.argv[1])
