"""Popup text buffers, animation timers, menu flags and item selection via the command stack."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ("UI_OpenToastPopup", "UI_OpenToastPopup_f", "UI_FadeItem_f")
RVAS = {
    "t6mp_msstore": (0x403880, 0x41F4C0, 0x41EE10),
    "t6zm_msstore": (0x4043B0, 0x4207E0, 0x420130),
    "t6sp_msstore": (0x39C8B0, 0x3B1110, 0x3B0A60),
}
# UI info, command TLS offset, clientGameStates, atoi, menu lookup, clock, initialized and time base.
LAYOUT = {
    "t6mp_msstore": (0x21214C0, 0xB0, 0x1EF91E0, 0x8A7DC0, 0x418960, 0x8A7BA0, 0x449E974, 0x21E448C),
    "t6zm_msstore": (0x211F540, 0xB0, 0x1EF7260, 0x8A5DC0, 0x419C80, 0x8A5BA0, 0x449CA04, 0x21E250C),
    "t6sp_msstore": (0x1C948E0, 0x88, 0x1C14EE8, 0x738D10, 0x3AA030, 0x738AE0, 0x4138A84, 0x1D55FD8),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    sources = ["ui/ui_toast_store.cpp", "qcommon/cmd.cpp", "qcommon/com_clients.cpp", "universal/q_shared.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_toast_probe.cpp", tmp, sources, defines)
        lib.ToastStart.argtypes = [C.c_uint, C.c_void_p]
        lib.CheckToast.argtypes = [C.c_void_p, C.c_void_p, C.c_uint, C.c_uint]
        info, tls, states, atoi, find, clock, initialized, base = LAYOUT[build]
        replay.hook(mem, find, C.cast(lib.Find, C.c_void_p).value)
        replay.set_pointer(mem, atoi, C.cast(lib.ToInt, C.c_void_p).value)
        replay.set_pointer(mem, clock, C.cast(lib.Clock, C.c_void_p).value)
        mem[initialized:initialized + 4] = (1).to_bytes(4, "little")
        mem[base:base + 4] = bytes(4)
        assert not lib.ToastStart(tls, mem.addr + states)
        try:
            for op, rva in enumerate(RVAS[build]):
                for seed in range(4096):
                    assert not lib.CheckToast(mem.addr + rva, mem.addr + info, op, seed), (NAMES[op], seed)
                print(NAMES[op], "4096 inputs identical", flush=True)
        finally:
            assert not lib.EndCommands()


if __name__ == "__main__":
    main(sys.argv[1])
