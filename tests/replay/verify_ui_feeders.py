"""Dynamic menu rows: navigation, adding localized cells, clearing and reusing rows."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ("UI_OverrideKeyPress", "UI_AddToFeeder", "UI_AddToFeederExtended", "UI_ClearFeeder")
RVAS = {
    "t6mp_msstore": (0x3F44D0, 0x3F4EE0, 0x3F5110, 0x3F53A0),
    "t6zm_msstore": (0x3F4670, 0x3F5080, 0x3F52B0, 0x3F5540),
    "t6sp_msstore": (0x391190, 0x391980, 0x391BB0, 0x391E40),
}
# UI_FeederCount, Item_ListBox_Viewmax and SetCursorPos, Menu_GetMatchingItemByNumber,
# UI_SafeTranslateString, original I_strncpyz (inlined in the originals under test).
HOOKS = {
    "t6mp_msstore": (0x3F3400, 0x421300, 0x422310, 0x4184C0, 0x3FF450, 0x471B00),
    "t6zm_msstore": (0x3F35A0, 0x422620, 0x423630, 0x4197E0, 0x3FFFF0, 0x4727F0),
    "t6sp_msstore": (0x390250, 0x3B2ED0, 0x3B3EF0, 0x3A9B90, 0x398B70, 0x400F30),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", n) for b, row in RVAS.items()
             for n, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + ([] if build == "t6mp_msstore" else ["T6_STORE_" + build[2:4].upper()])
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_feeders_probe.cpp", tmp, ["ui/ui_feeders_store.cpp"], defines)
        lib.FeederHook.restype = C.c_void_p
        lib.CheckFeeder.argtypes = [C.c_void_p, C.c_void_p, C.c_uint, C.c_uint]
        for i, rva in enumerate(HOOKS[build][:-1]):
            replay.hook(mem, rva, lib.FeederHook(i))
        for op, rva in enumerate(RVAS[build]):
            for seed in range(4096):
                diff = lib.CheckFeeder(mem.addr + rva, mem.addr + HOOKS[build][-1], op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "4096 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
