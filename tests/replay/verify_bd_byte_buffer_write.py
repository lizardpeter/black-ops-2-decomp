"""Store byte-buffer sizing and write passes. Verify tags, bytes, cursor, size, warnings and partial writes."""
import ctypes as C
import itertools
import pathlib
import struct
import sys

import replay

NAMES = ["BdBytePackerAppendBuffer", "BdByteBufferWrite", "BdByteBufferWriteDataType", "BdByteBufferWriteNAN",
         "BdByteBufferWriteNoType", "BdByteBufferWriteBool", "BdByteBufferWriteUByte8", "BdByteBufferWriteUInt16",
         "BdByteBufferWriteUInt32", "BdByteBufferWriteUInt64", "BdByteBufferWriteInt32", "BdByteBufferWriteInt64",
         "BdByteBufferWriteFloat32", "BdByteBufferWriteBlob", "BdByteBufferWriteString", "BdByteBufferWriteArrayStart",
         "BdByteBufferArrayEnd"]
RVA = {
    "t6mp_msstore": [0x80FA70, 0x80DFB0, 0x80E1F0, 0x80E4A0, 0x80E500, 0x80E150, 0x80E6B0, 0x80E750, 0x80E7F0,
                     0x80E8A0, 0x80E330, 0x80E3E0, 0x80E270, 0x80E0E0, 0x80E560, 0x80E010, 0x80D450],
    "t6zm_msstore": [0x80D560, 0x80BAF0, 0x80BD30, 0x80BFE0, 0x80C040, 0x80BC90, 0x80C1F0, 0x80C290, 0x80C330,
                     0x80C3E0, 0x80BE70, 0x80BF20, 0x80BDB0, 0x80BC20, 0x80C0A0, 0x80BB50, 0x80AF90],
}
HOOKS = {"t6mp_msstore": [0x7D0300, 0x870AA8, 0x870ABA], "t6zm_msstore": [0x7CDE40, 0x86E598, 0x86E5AA]}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", name) for b, row in RVA.items() for rva, name in zip(row, NAMES)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("bd_byte_buffer_write_probe.cpp", tmp, ["demonware/bd_byte_buffer_write.cpp"])
        for pos, hook in zip(HOOKS[build], (lib.Warning, lib.Move, lib.Find)):
            replay.hook(mem, pos, C.cast(hook, C.c_void_p).value)
        ptr = C.c_void_p
        lib.RunWrite.argtypes = [ptr, C.c_uint, ptr, C.c_ulonglong, ptr, C.c_uint, ptr, ptr]
        lib.RunWrite.restype = C.c_int
        buf = C.create_string_buffer(0x38)
        data = C.create_string_buffer(64)
        source = C.create_string_buffer(b"abcd\0efghijklmnop")
        cases = 0
        for op, pos in enumerate(RVA[build]):
            values = [0, 1, 0xFFFF, 0xFFFFFFFF, 0x7FFFFFFF, 0x4F000000, 0x7FC01234, 0x80000000,
                      0x123456789ABCDEF0, 0x7FFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF]
            if op == 0:
                values = [0, 2, 4, 16]
            for checked, room, value in itertools.product((0, 1), (None, 0, 1, 2, 4, 5, 7, 8, 9, 10, 16), values):
                inputs = [(source, 6)]
                if op in (0, 1, 13, 14, 15):
                    inputs = [(source, 0), (source, 1), (source, 4), (source, 8), (None, 3)]
                for text, length in inputs:
                    results = []
                    for fn in (replay.base_of(mem) + pos, None):
                        data.raw = b"\xCD" * len(data)
                        addr = C.addressof(data) if room is not None else 0
                        cursor = addr + 3 if addr else 0
                        struct.pack_into("<I4xQQQBBB", buf, 16, 3 + (room or 0), addr, addr, cursor, checked,
                                         1 - checked, 0)
                        message, next_pos = C.create_string_buffer(300), C.c_uint(0xCAFE)
                        result = lib.RunWrite(fn, op, buf, value, text, length, C.byref(next_pos), message)
                        results.append((result, buf.raw, data.raw, next_pos.value, message.value))
                    assert results[0] == results[1], (NAMES[op], checked, room, value, length, results)
                    cases += 1
        print(f"{cases} byte buffer write cases passed")


if __name__ == "__main__":
    main(sys.argv[1])
