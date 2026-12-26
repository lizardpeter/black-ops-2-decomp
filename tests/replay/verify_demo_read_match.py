"""Replay Demo_ReadMatchState with the original bit reader, delta reader, field tables and clip writer."""
import ctypes as C
import itertools
import pathlib
import struct
import sys

import replay

# Reader, demo, demo_defaultSnapInfo, clients, cl_maxLocalClients, MSG_ReadBit, MSG_ReadBits,
# MSG_GetNetFieldList, MSG_ReadDeltaFields, MSG_WriteDeltaStruct.
ADDRESSES = {
    "t6mp_msstore": (0x5EAD30, 0x25A3280, 0x2656748, 0xE61BF8, 0xE5CA9C,
                     0x3AC400, 0x3AEDA0, 0x3B8B80, 0x3AE030, 0x3C1450),
    "t6zm_msstore": (0x5EAC40, 0x25A1300, 0x26547C8, 0xE5FC78, 0xE5AB1C,
                     0x3AC740, 0x3AF0E0, 0x3B8EC0, 0x3AE370, 0x3C1790),
}
# BigLong and BigShort are function pointers initialized at startup.
SWAP = {"t6mp_msstore": (0x41C4FA0, 0x471A80, 0x471A70), "t6zm_msstore": (0x41C3020, 0x472770, 0x472760)}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "Demo_ReadMatchState") for build, rvas in ADDRESSES.items()]


def main(exe):
    build = pathlib.Path(exe).stem
    addresses = (C.c_uint * 10)(*ADDRESSES[build])
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        big_long, long_no_swap, short_no_swap = SWAP[build]
        replay.set_pointer(mem, big_long, mem.addr + long_no_swap)
        replay.set_pointer(mem, big_long + 8, mem.addr + short_no_swap)
        lib = replay.build("demo_read_match_probe.cpp", tmp, ["demo/demo_read_match.cpp"],
                           defines=("T6_STORE", "_WIN64", "__int64=long long"))
        lib.MatchRun.argtypes = [C.c_void_p, C.c_void_p, C.c_bool] + [C.c_int] * 6 + [C.c_void_p]
        a, b = (C.create_string_buffer(lib.MatchSize()) for _ in range(2))
        # Playing, clip file, initialized, clip recording, full clip buffer, demo field list on write.
        for flags, index, packet, version in itertools.product(range(64), (0, 1, 5, 9), range(5), (12, 13)):
            args = (flags, index, packet, version, 1000, 50)
            timer = lib.MatchRun(mem.addr, addresses, True, *args, a)
            lib.MatchRun(mem.addr, addresses, False, *args, b)
            assert a.raw == b.raw, (args, next(i for i, (x, y) in enumerate(zip(a.raw, b.raw)) if x != y))
            if packet in (2, 3):
                assert struct.unpack_from("<i", a.raw, 8)[0] == 100 + index % 3  # B0801
            if packet == 4 and flags & 3 == 3:
                assert struct.unpack_from("<i", a.raw, 8)[0] == 740 and timer == -210  # B0802


if __name__ == "__main__":
    main(sys.argv[1])
