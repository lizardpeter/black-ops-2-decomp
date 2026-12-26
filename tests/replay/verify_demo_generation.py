"""Store keyframes including command emission, message initialization and embedding at capacity."""
import ctypes as C
import itertools
import pathlib
import sys

import replay

# Entry, demo, msgInit, MSG_Embed, MSG_InitHuffman, Demo_WriteClipCommandsInternal,
# Demo_GenerateUncompressedSnapshot and the memcpy slot used by MSG_Embed.
ADDRESSES = {
    "t6mp_msstore": (0x5E4830, 0x25A3280, 0x3FCE19C, 0x3AC5A0, 0x3ADD30, 0x5E5C40, 0x5E33B0, 0x8A7A60),
    "t6zm_msstore": (0x5E4740, 0x25A1300, 0x3FCC21C, 0x3AC8E0, 0x3AE070, 0x5E5B50, 0x5E32C0, 0x8A5A60),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "Demo_GenerateKeyFrameSnapshot")
             for build, rvas in ADDRESSES.items()]


def main(exe):
    build = pathlib.Path(exe).stem
    rvas = ADDRESSES[build]
    addresses = (C.c_uint * len(rvas))(*rvas)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_generation_probe.cpp", tmp, ["demo/demo_keyframe_store.cpp", "demo/demo_common.cpp"],
                           defines=("T6_STORE", "_WIN64"))
        lib.GenerateRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_int, C.c_int, C.c_int, C.c_void_p]
        for rva, fn in zip(rvas[4:7], [lib.GenerateInit, lib.GenerateClip, lib.GenerateSnap]):
            replay.hook(mem, rva, C.cast(fn, C.c_void_p).value)
        replay.set_pointer(mem, rvas[7], C.cast(lib.GenerateCopy, C.c_void_p).value)
        a, b = (C.create_string_buffer(lib.GenerateSize()) for _ in range(2))
        cases = itertools.product(range(3), range(256), (0, 1, 2, 31, 8192, 65534, 65535, 65536))
        for n, args in enumerate(cases, 1):
            lib.GenerateRun(replay.base_of(mem), addresses, *args, a)
            lib.GenerateRun(None, addresses, *args, b)
            if a.raw != b.raw:
                offset = next(i for i, pair in enumerate(zip(a.raw, b.raw)) if pair[0] != pair[1])
                raise AssertionError((args, offset, a.raw[offset:offset + 12], b.raw[offset:offset + 12]))
        print(f"{build}: {n} keyframe generation calls and entire output buffers identical")


if __name__ == "__main__":
    main(sys.argv[1])
