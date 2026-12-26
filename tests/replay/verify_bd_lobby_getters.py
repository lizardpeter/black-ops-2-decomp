"""Store lobby service accessors. Compare every cache slot, both returns, allocations, logs and initialized fields."""
import ctypes as C
import itertools
import pathlib
import struct
import sys

import replay

NAMES = [
    "BdLobbyGetAntiCheat", "BdLobbyGetContentStreaming", "BdLobbyGetCounter", "BdLobbyGetDML",
    "BdLobbyGetEventLog", "BdLobbyGetGroup", "BdLobbyGetKeyArchive", "bdLobbyService_getLeague",
    "BdLobbyGetMatchMaking", "bdLobbyService_getMessaging", "BdLobbyGetPooledStorage", "BdLobbyGetProfiles",
    "BdLobbyGetRichPresence", "BdLobbyGetStats", "BdLobbyGetStorage", "BdLobbyGetTags",
    "bdLobbyService_getTitleUtilities", "BdLobbyGetTwitch", "BdLobbyGetTwitter", "BdLobbyGetVoteRank",
    "BdLobbyGetYouTube", "bdLobbyService_getStatus", "BdLobbyConnectionGetStatus", "BdConstructTitleUtilities",
    "BdTitleUtilitiesSetEventLog",
]
RVA = {
    "t6mp_msstore": [
        0x7ECE90, 0x7ECF40, 0x7ECFF0, 0x7ED0A0, 0x7ED150, 0x7ED200, 0x7ED2B0, 0x7ED360,
        0x7ED410, 0x7ED4C0, 0x7ED570, 0x7ED620, 0x7ED6D0, 0x7ED780, 0x7ED870, 0x7ED920,
        0x7ED9D0, 0x7EDB40, 0x7EDBE0, 0x7EDC90, 0x7EDD40, 0x7ED830, 0x803EF0, 0x7F4F40, 0x7E29D0],
    "t6zm_msstore": [
        0x7EA9D0, 0x7EAA80, 0x7EAB30, 0x7EABE0, 0x7EAC90, 0x7EAD40, 0x7EADF0, 0x7EAEA0,
        0x7EAF50, 0x7EB000, 0x7EB0B0, 0x7EB160, 0x7EB210, 0x7EB2C0, 0x7EB3B0, 0x7EB460,
        0x7EB510, 0x7EB680, 0x7EB720, 0x7EB7D0, 0x7EB880, 0x7EB370, 0x801A30, 0x7F2A80, 0x7E0510],
}
HOOKS = {"t6mp_msstore": [0x80C5C0, 0x7D0300, 0x7F0910, 0x7F6070],
         "t6zm_msstore": [0x80A100, 0x7CDE40, 0x7EE450, 0x7F3BB0]}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", name) for b, row in RVA.items() for rva, name in zip(row, NAMES)]


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("bd_lobby_getters_probe.cpp", tmp, ["demonware/bd_lobby_getters_store.cpp",
                                                              "demonware/bd_event_log.cpp"])
        for pos, hook in zip(HOOKS[build], (lib.AllocHook, lib.LogHook, lib.StreamingHook, lib.PooledHook)):
            replay.hook(mem, pos, C.cast(hook, C.c_void_p).value)
        ptr = C.c_void_p
        lib.RunLobby.argtypes = [ptr, C.c_int, ptr, ptr, C.c_int, ptr]
        lib.RunLobby.restype = C.c_uint
        lobby = C.create_string_buffer(0x4B8)
        connection = C.create_string_buffer(0xC0)
        count = 0
        for op, pos in enumerate(RVA[build]):
            for status, ready, cached, mode in itertools.product((None, -1, 0, 1, 2, 3), (0, 1), (0, 1), (0, 1, 2, 4)):
                results = []
                for fn in (replay.base_of(mem) + pos, None):
                    C.memset(lobby, 0, len(lobby))
                    struct.pack_into("<Q", lobby, 8, 0x12345678)
                    if cached:
                        for i in range(0x10, 0x118, 8):
                            struct.pack_into("<Q", lobby, i, 0x84000000 + i)
                    struct.pack_into("<i", connection, 0x64, status or 0)
                    struct.pack_into("<QB", lobby, 0x408, 0 if status is None else C.addressof(connection), ready)
                    trace = C.create_string_buffer(424)
                    result = lib.RunLobby(fn, op, lobby, connection, mode, trace)
                    results.append((result, lobby.raw, trace.raw))
                assert results[0] == results[1], (NAMES[op], status, ready, cached, mode, [r[2][:210] for r in results])
                count += 1
        print(f"{count} lobby cases passed")


if __name__ == "__main__":
    main(sys.argv[1])
