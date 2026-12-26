"""Playlist name and description, lock state, pending data and localized wager amounts."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("Playlist_GetPlaylistName", "Playlist_GetPlaylistDescription")
RVAS = {
    "t6mp_msstore": (0x410A20, 0x410AC0),
    "t6zm_msstore": (0x411DB0, 0x411E50),
    "t6sp_msstore": (0, 0x3A4FA0),
}
DATA = {
    "t6mp_msstore": (0x4295D88, 0x3ED9A14, 0xA53D88, 0x40ACE10),
    "t6zm_msstore": (0x4293E08, 0x3ED7A94, 0xA51D88, 0x40AAE90),
    "t6sp_msstore": (0x4030E51, 0x3D58870, 0x8A1A04, 0x3E5F360),
}
HOOKS = {
    "t6mp_msstore": (0x403D10, 0x410C10, 0x3FF450, 0x3FF7F0, 0xB0350, 0x472000),
    "t6zm_msstore": (0x404840, 0x411FA0, 0x3FFFF0, 0x400390, 0xB02A0, 0x472CF0),
    "t6sp_msstore": (0x39CD50, 0, 0x398B70, 0x398F10, 0xD23B0, 0x401430),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True) if rva]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_playlist_labels_probe.cpp", tmp, ["ui/ui_playlist_labels_store.cpp"], defines)
        lib.CheckLabel.argtypes = [C.c_void_p] * 5 + [C.c_uint, C.c_uint]
        hooks = (lib.Open, lib.Lock, lib.Translate, lib.Replace, lib.Format, lib.Compose)
        for addr, fn in zip(HOOKS[build], hooks, strict=True):
            if addr:
                replay.hook(mem, addr, C.cast(fn, C.c_void_p).value)
        data = [mem.addr + x for x in DATA[build]]
        for op, rva in enumerate(RVAS[build]):
            if not rva:
                continue
            for seed in range(8192):
                diff = lib.CheckLabel(mem.addr + rva, *data, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
