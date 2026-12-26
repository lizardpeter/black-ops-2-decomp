"""Check playlist player totals, map packs, entry indices and localized labels."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("Playlist_GetPlayerCount", "Playlist_GetMapPacksUsedByPlaylist", "Playlist_GetCurrentEntry",
         "Playlist_GetLocalizedGametypeName", "UI_GetGameTypeDisplayName")
RVAS = {
    "t6mp_msstore": (0x410940, 0x411070, 0x411D30, 0x412160, 0),
    "t6zm_msstore": (0x411CD0, 0x412400, 0x4130C0, 0x413490, 0x3FE1E0),
    "t6sp_msstore": (0x3A4EC0, 0x3A50F0, 0, 0, 0),
}
# Group counts, touched flag and getter, playlists, entries, default entry, live maps, shared UI.
LAYOUT = {
    "t6mp_msstore": (0x4270D90, 0x4270D81, 0x585CB0, 0x40ACE10, 0x40B8FE0, 0xA617D8, 0x913060, 0x2126570),
    "t6zm_msstore": (0x426EE10, 0x426EE01, 0x587180, 0x40AAE90, 0x40B7060, 0xA5F808, 0x911060, 0x21245F0),
    "t6sp_msstore": (0x402FD70, 0x402FD53, 0x501050, 0x3E5F360, 0x3E6B530, 0x8B6DD8, 0x795010, 0x1CA5F20),
}
HOOKS = {
    "t6mp_msstore": (0x471EC0, 0x585580, 0x58C180, 0x413220, 0x411850, 0x471C80, 0x3FF450),
    "t6zm_msstore": (0x472BB0, 0x586A50, 0x58D260, 0x414530, 0x412BE0, 0x472970, 0x3FFFF0),
    "t6sp_msstore": (0x4012F0, 0x500CA0, 0x501690, 0x3A6B40, 0x3A5710, 0x4010B0, 0x398B70),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True) if rva]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    sources = ["ui/ui_playlist_queries_store.cpp", "universal/q_shared.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_playlist_queries_probe.cpp", tmp, sources, defines)
        lib.CheckQuery.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_void_p, C.c_uint, C.c_uint]
        layout = (C.c_uint * 8)(*LAYOUT[build])
        targets = (lib.Format, lib.Group, lib.MapIndex, lib.Current, lib.Find, lib.Compare, lib.Translate)
        for rva, target in zip(HOOKS[build], targets, strict=True):
            replay.hook(mem, rva, C.cast(target, C.c_void_p).value)
        for op, rva in enumerate(RVAS[build]):
            if rva:
                for seed in range(4096):
                    diff = lib.CheckQuery(mem.addr, layout, mem.addr + rva, op, seed)
                    assert not diff, (NAMES[op], seed, diff)
                print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
