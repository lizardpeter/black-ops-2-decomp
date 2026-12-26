"""Original byte-buffer readers versus the native Store sources, including truncation, tags and cursor state."""
import ctypes as C
import itertools
import pathlib
import struct
import sys

import replay

NAMES = ["BdByteBufferRead" + suffix for suffix in (
    "DataType", "Bool", "UByte8", "UInt16", "UInt32", "UInt64", "Int32", "Int64", "Float32", "Blob",
    "String", "AndAllocateBlob", "ArrayStart")]
RVA = {
    "t6mp_msstore": [0x80D750, 0x80D680, 0x80DC70, 0x80DD40, 0x80DE10, 0x80DEE0, 0x80D9A0, 0x80DA70, 0x80D8D0,
                     0x80D5A0, 0x80DB40, 0x80D3B0, 0x80D460],
    "t6zm_msstore": [0x80B290, 0x80B1C0, 0x80B7B0, 0x80B880, 0x80B950, 0x80BA20, 0x80B4E0, 0x80B5B0, 0x80B410,
                     0x80B0E0, 0x80B680, 0x80AEF0, 0x80AFA0],
}
HOOKS = {
    "t6mp_msstore": [0x7D0300, 0x870AA8, 0x811A70, 0x80C5C0, 0x80C600],
    "t6zm_msstore": [0x7CDE40, 0x86E598, 0x80F560, 0x80A100, 0x80A140],
}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", name) for b, row in RVA.items() for rva, name in zip(row, NAMES)]


def inputs(op, checked):
    tag = bytes([(8, 1, 3, 6, 8, 10, 7, 9, 13, 19, 16, 19, 108)[op]]) if checked else b""
    if op == 12:
        return [bytes((marker, kind)) + struct.pack("<II", 16, 7) for marker in (0, 107, 108) for kind in (0, 8)]
    if op in (9, 11):
        return [tag + (b"\x08" if checked else b"") + struct.pack("<I", n) + b"HELLO" for n in (0, 5, 8)]
    if op == 10:
        return [tag + s for s in (b"\0", b"demo\0more", b"unterminated")]
    return [tag + struct.pack("<Q", x) for x in (0, 1, 0x7FC00020, 0xD2F4709A835126FF)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("bd_byte_buffer_read_probe.cpp", tmp, ["demonware/bd_byte_buffer_read.cpp",
                                                                 "demonware/bd_remote_task.cpp"])
        for pos, hook in zip(HOOKS[build], (lib.Warning, lib.Move, lib.Type, lib.Allocate, lib.Free)):
            replay.hook(mem, pos, C.cast(hook, C.c_void_p).value)
        ptr = C.c_void_p
        lib.RunRead.argtypes = [ptr, C.c_uint, ptr, C.c_uint, C.c_uint, ptr]
        lib.RunRead.restype = None
        data, buffer = C.create_string_buffer(64), C.create_string_buffer(0x38)
        addr = C.addressof(data)
        cases = 0
        for op, pos in enumerate(RVA[build]):
            for checked in (0, 1):
                samples = inputs(op, checked)
                if checked:
                    samples.append(b"\x14\x07\x06")
                for text in samples:
                    sizes = (0, 1, 3, 5, 16) if op >= 9 else (0,)
                    modes = (0, 1, 2) if op >= 9 else (0,)
                    for n, size, mode in itertools.product(range(len(text) + 1), sizes, modes):
                        results = []
                        for fn in (replay.base_of(mem) + pos, None):
                            data.raw = b"pre" + text
                            struct.pack_into("<I4xQQQBBB", buffer, 16, 3 + n, addr, addr + 3, addr + 3 + n,
                                             checked, 1 - checked, 0)
                            result = C.create_string_buffer(388)
                            lib.RunRead(fn, op, buffer, size, mode, result)
                            results.append((result.raw, buffer.raw, data.raw))
                        assert results[0] == results[1], (NAMES[op], text, checked, n, size, mode, results)
                        cases += 1
        print(f"{cases} byte buffer read cases passed")


if __name__ == "__main__":
    main(sys.argv[1])
