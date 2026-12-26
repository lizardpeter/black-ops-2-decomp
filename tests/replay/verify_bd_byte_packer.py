"""Check all 16-bit values and encoded pairs, plus short buffers, sizing and offset boundaries."""
import ctypes as C
import itertools
import pathlib
import sys

import replay

NAMES = ["BdBytePacker" + n for n in ("AppendEncodedUInt16", "RemoveEncodedUInt16", "RewindBytes", "SkipBytes")]
RVA = {
    "t6mp_msstore": (0x80FB30, 0x80FD70, 0x80FEB0, 0x80FED0, 0x7D0300),
    "t6zm_msstore": (0x80D620, 0x80D860, 0x80D9A0, 0x80D9C0, 0x7CDE40),
}
FUNCTIONS = [(b, f"{0x140000000 + pos:X}", name) for b, row in RVA.items() for pos, name in zip(row, NAMES)]


def inputs(op):
    if op <= 1:
        for n in range(65536):
            yield 4, 2, n, 0
        yield from itertools.product(range(5), (2, 0xFFFFFFFF), (0, 127, 128, 255, 32767, 32768, 65535),
                                     (0, 1) if op == 0 else (0,))
    else:
        edges = (0, 1, 2, 7, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF)
        yield from itertools.product(edges, edges, edges, (0, 1))


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("bd_byte_packer_probe.cpp", tmp, ["demonware/bd_byte_packer.cpp",
                           "demonware/bd_byte_buffer_write.cpp", "demonware/bd_remote_task.cpp"])
        replay.hook(mem, RVA[build][-1], C.cast(lib.Warning, C.c_void_p).value)
        lib.Compare.argtypes = [C.c_void_p] + [C.c_uint] * 5
        lib.Compare.restype = C.c_int
        cases = 0
        for op, pos in enumerate(RVA[build][:-1]):
            for args in inputs(op):
                assert lib.Compare(replay.base_of(mem) + pos, op, *args) == 0, (NAMES[op], args)
                cases += 1
        print(f"{cases} byte packer cases passed")


if __name__ == "__main__":
    main(sys.argv[1])
