"""Compare buffer allocation, cursors, destructor ordering and ownership against the Store builds."""
import ctypes as C
import itertools
import pathlib
import struct
import sys

import replay

NAMES = ["BdDestroyReferencable", "BdDeleteReferencable", "BdDestroyByteBuffer", "BdDeleteByteBuffer",
         "BdByteBufferAllocateBuffer", "BdByteBufferGetDataSize"]
RVA = {
    "t6mp_msstore": [0x80FF40, 0x7DA5D0, 0x80D230, 0x7EC5B0, 0x80D280, 0x80D300],
    "t6zm_msstore": [0x80DA30, 0x7D8110, 0x80AD70, 0x7EA0F0, 0x80ADC0, 0x80AE40],
}
HOOKS = {
    "t6mp_msstore": [0x8C0570, 0x8C49A0, 0x80C5C0, 0x80C600, 0x7D0300],
    "t6zm_msstore": [0x8BE570, 0x8C29A0, 0x80A100, 0x80A140, 0x7CDE40],
}
FUNCTIONS = [(b, f"{0x140000000 + pos:X}", name) for b, row in RVA.items() for pos, name in zip(row, NAMES)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("bd_buffer_lifetime_probe.cpp", tmp, ["demonware/bd_byte_buffer.cpp"])
        ref, table, *hooks = HOOKS[build]
        for pos, target in zip(hooks, (lib.Allocate, lib.Free, lib.Warn)):
            replay.hook(mem, pos, C.cast(target, C.c_void_p).value)
        ptr = C.c_void_p
        lib.Lifetime.argtypes = [ptr, C.c_uint, C.c_uint, ptr, ptr, ptr, ptr, ptr]
        lib.Lifetime.restype = None
        base = replay.base_of(mem)
        buffer, data = C.create_string_buffer(56), C.create_string_buffer(128)
        addr = C.addressof(data)
        cases = 0
        for op, pos in enumerate(RVA[build]):
            flags = [*range(8), 0xFFFFFFFF] if op in (1, 3) else [0]
            for size, allocated, existing, owner, delta, flag in itertools.product(
                    (0, 1, 32, 0xFFFFFFFF), (0, addr), (0, addr + 16), (0, 1), (-1, 0, 13, 32), flags):
                outputs = []
                for fn in (base + pos, None):
                    buffer.raw = b"\xcd" * 56
                    struct.pack_into("<I4xQQQBBB", buffer, 16, size, existing, addr + 18, addr + 16 + delta, 1, 0, owner)
                    trace = C.create_string_buffer(304)
                    lib.Lifetime(fn, op, flag, buffer, allocated, base + ref, base + table, trace)
                    outputs.append((buffer.raw, trace.raw))
                assert outputs[0] == outputs[1], (NAMES[op], size, allocated, existing, owner, delta, flag, outputs)
                cases += 1
        print(f"{cases} buffer lifetime cases passed")


if __name__ == "__main__":
    main(sys.argv[1])
