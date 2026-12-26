"""Replay theater player deltas from both Store exes, including the followed player and clip recording."""
import ctypes as C
import itertools
import pathlib
import sys

import replay

# Reader, demo, demo_defaultSnapInfo, demo_client, clients, cl_maxLocalClients, MSG_ReadBit,
# MSG_ReadDeltaPlayerstate, MSG_WriteDeltaPlayerstate, Dvar_GetInt.
ADDRESSES = {
    "t6mp_msstore": (0x5EAF60, 0x25A3280, 0x2656748, 0x25A3240, 0xE61BF8, 0xE5CA9C,
                     0x3AC400, 0x3B1150, 0x3BDED0, 0x46B950),
    "t6zm_msstore": (0x5EAE70, 0x25A1300, 0x26547C8, 0x25A12C0, 0xE5FC78, 0xE5AB1C,
                     0x3AC740, 0x3B1490, 0x3BE210, 0x46C640),
}
# Demo_WritePlayerStates, svs, svsHeader, level, demo_defaultPlayerState.
WRITERS = {
    "t6mp_msstore": (0x5F2230, 0x2FFD580, 0x2121180, 0x1D05980, 0x2653B30),
    "t6zm_msstore": (0x5F2130, 0x2FFB600, 0x211F200, 0x1D03A00, 0x2651BB0),
}
# __chkstk, memcpy, memset, memcmp, atoi, BigLong, LongNoSwap, ShortNoSwap
IMPORTS = {
    "t6mp_msstore": (0x8706C0, 0x8A7A60, 0x8A79E0, 0x8A7A30, 0x8A7DC0, 0x41C4FA0, 0x471A80, 0x471A70),
    "t6zm_msstore": (0x86E1B0, 0x8A5A60, 0x8A59E0, 0x8A5A30, 0x8A5DC0, 0x41C3020, 0x472770, 0x472760),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "Demo_ReadPlayerStates") for build, rvas in ADDRESSES.items()]
FUNCTIONS += [(build, f"{0x140000000 + rvas[0]:X}", "Demo_WritePlayerStates") for build, rvas in WRITERS.items()]


def recording_cases():
    # Final killcam, archive time present, live-stream flag, full buffer, initial partial byte,
    # only the last client has no forced spectator target.
    for flags, session, pm in itertools.product(range(32), range(4), (0, 9, 10, 11)):
        yield flags, 1, 1, session, pm
    for flags, active in itertools.product((*range(8), 32, 34), (0, 0x2AAAA, 0x3FFFF)):
        yield flags, 18, active, 0, 10
        yield flags, 18, active, 0, 0


def cases():
    # Playing, clip file, initialized, recording, full recording buffer, partial byte in clip.
    for flags in range(1, 64, 2):
        for count in (1, 3, 18):
            for mask in (0, 1, 0x15555, 0x3FFFF):
                yield flags, count, mask, 6, count - 1, 1000, 50
    # Outside playback the field lists differ. Use just presence bits to isolate the playback test.
    for flags in (0, 2, 4, 6):
        yield flags, 8, 0, 6, 2, 1000, 50
    # Different Dvar_GetInt representations. Include a player present in the middle of the message.
    for kind, client in ((0, 0), (1, 1), (2, 3), (7, 7), (8, 2)):
        yield 15, 8, 0x55, kind, client, 1000, 0
    for client in range(18):
        for time in (850, 1000, 1200 + client, 1500):
            yield 47, 18, 1 << client, 6, client, time, 250


def main(exe):
    build = pathlib.Path(exe).stem
    addresses = (C.c_uint * 10)(*ADDRESSES[build])
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        sources = ["demo/demo_read_players.cpp", "demo/demo_adjust_time.cpp", "demo/demo_record_players.cpp"]
        lib = replay.build("demo_read_players_probe.cpp", tmp, sources, defines=("T6_STORE", "_WIN64", "__int64=long long"))
        stack, copy, fill, compare, atoi, big_long, long_no_swap, short_no_swap = IMPORTS[build]
        mem[stack] = 0xC3  # __chkstk reads the Windows TEB
        for slot, hook in ((copy, lib.PlayerCopy), (fill, lib.PlayerSet), (compare, lib.PlayerCompare), (atoi, lib.PlayerAtoi)):
            replay.set_pointer(mem, slot, C.cast(hook, C.c_void_p).value)
        replay.set_pointer(mem, big_long, mem.addr + long_no_swap)
        replay.set_pointer(mem, big_long + 8, mem.addr + short_no_swap)
        lib.CheckPlayers.argtypes = [C.c_void_p, C.c_void_p] + [C.c_int] * 7
        for args in cases():
            result = lib.CheckPlayers(mem.addr, addresses, *args)
            assert result == 0, (args, result)
        writer = (C.c_uint * 5)(*WRITERS[build])
        lib.CheckRecording.argtypes = [C.c_void_p] * 3 + [C.c_int] * 5
        for args in recording_cases():
            result = lib.CheckRecording(mem.addr, addresses, writer, *args)
            assert result == 0, (args, result)
        lib.CheckRoundTrip.argtypes = [C.c_void_p] * 3 + [C.c_int] * 5
        for flags, count, session, pm in itertools.product((0, 1, 2, 32), (1, 3, 18), range(4), (0, 10)):
            for number in sorted({0, count // 2, count - 1}):
                args = flags, count, session, pm, number
                result = lib.CheckRoundTrip(mem.addr, addresses, writer, *args)
                assert result == 0, ("round trip", args, result)


if __name__ == "__main__":
    main(sys.argv[1])
