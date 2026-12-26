"""Compare bit-buffer tag names and truncation with the Store executables."""
import ctypes as C
import itertools
import pathlib
import sys

import replay

TARGETS = {
    "t6mp_msstore": (0x811A70, 0x870AA2),
    "t6zm_msstore": (0x80F560, 0x86E592),
}
FUNCTIONS = [(build, f"{0x140000000 + pos:X}", "BdBitBufferTypeToString") for build, (pos, _) in TARGETS.items()]


def main(exe):
    build = pathlib.Path(exe).stem
    pos, copy = TARGETS[build]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("bd_bit_buffer_probe.cpp", tmp, ["demonware/bd_bit_buffer.cpp"])
        replay.hook(mem, copy, C.cast(lib.Copy, C.c_void_p).value)
        lib.Format.argtypes = [C.c_void_p, C.c_int, C.c_void_p, C.c_size_t]
        lib.Format.restype = None
        tags = [-(1 << 31), -1, *range(256), (1 << 31) - 1]
        cases = 0
        for tag, size, null in itertools.product(tags, [*range(20), 40, 1 << 32], (False, True)):
            outputs = []
            for fn in (replay.base_of(mem) + pos, None):
                buf = C.create_string_buffer(b"\xcc" * 48)
                lib.Format(fn, tag, None if null else C.byref(buf, 4), size)
                outputs.append(buf.raw)
            assert outputs[0] == outputs[1], (tag, size, null, outputs)
            cases += 1
        print(f"{cases} bit buffer type name cases passed")


if __name__ == "__main__":
    main(sys.argv[1])
