"""Run the menu commands with a real CmdArgs stack on both sides."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ("UI_MoveFeeder_f", "UI_AddToFeeder_f", "UI_AddToFeederExtended_f", "UI_ClearFeeder_f",
         "UI_ClearFeederWithoutResetCursor_f", "UI_RaiseFeederEvent_f", "UI_ChangeRowStatus_f", "UI_PlaySound_f")
RVAS = {
    "t6mp_msstore": (0x41F880, 0x41FC50, 0x41FCF0, 0x41FE20, 0x41FE70, 0x41FEC0, 0x420050, 0x420190),
    "t6zm_msstore": (0x420BA0, 0x420F70, 0x421010, 0x421140, 0x421190, 0x4211E0, 0x421370, 0x4214B0),
    "t6sp_msstore": (0x3B14D0, 0x3B18E0, 0x3B1980, 0x3B1AB0, 0x3B1B00, 0x3B1B50, 0x3B1CA0, 0x3B1DE0),
}
# Menu_FindItemByName, UI_FeederCount, Item_ListBox_Viewmax and SetCursorPos, UI_FeederSelection,
# UI_AddToFeeder, UI_AddToFeederExtended, UI_ClearFeeder, UI_RaiseFeederEvent, Menu_GetMatchingItemByNumber,
# SND_GetNewCommand, SND_CommandPush, SND_Play.
HOOKS = {
    "t6mp_msstore": (0x418960, 0x3F3400, 0x421300, 0x422310, 0x3F4AB0, 0x3F4EE0, 0x3F5110, 0x3F53A0,
                     0x3F54F0, 0x4184C0, 0x56E140, 0x56E1B0, 0x56CB20),
    "t6zm_msstore": (0x419C80, 0x3F35A0, 0x422620, 0x423630, 0x3F4C50, 0x3F5080, 0x3F52B0, 0x3F5540,
                     0x3F5690, 0x4197E0, 0x56F4A0, 0x56F510, 0x56DE80),
    "t6sp_msstore": (0x3AA030, 0x390250, 0x3B2ED0, 0x3B3EF0, 0x391700, 0x391980, 0x391BB0, 0x391E40,
                     0x391F90, 0x3A9B90, 0x4F8100, 0x4F8170, 0x4F6DA0),
}
# Command TLS offset, clientGameStates, g_snd_init, atoi, I_stricmp.
LAYOUT = {
    "t6mp_msstore": (0xB0, 0x1EF91E0, 0x24A3584, 0x8A7DC0, 0x471C80),
    "t6zm_msstore": (0xB0, 0x1EF7260, 0x24A1604, 0x8A5DC0, 0x472970),
    "t6sp_msstore": (0x88, 0x1C14EE8, 0x2111C84, 0x738D10, 0x4010B0),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", n) for b, row in RVAS.items()
             for n, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + ([] if build == "t6mp_msstore" else ["T6_STORE_" + build[2:4].upper()])
    sources = ["ui/ui_feeder_commands_store.cpp", "ui/ui_menu_controls_store.cpp", "ui/ui_open_menu_store.cpp",
               "qcommon/cmd.cpp", "qcommon/com_clients.cpp"]
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("ui_feeder_commands_probe.cpp", tmp, sources, defines)
        lib.CommandHook.restype = C.c_void_p
        lib.CommandStart.argtypes = [C.c_uint, C.c_void_p, C.c_void_p, C.c_void_p]
        lib.CheckCommand.argtypes = [C.c_void_p, C.c_uint, C.c_uint]
        tls, states, snd, atoi, compare = LAYOUT[build]
        for i, rva in enumerate(HOOKS[build]):
            replay.hook(mem, rva, lib.CommandHook(i))
        replay.set_pointer(mem, atoi, lib.CommandHook(13))
        assert not lib.CommandStart(tls, mem.addr + states, mem.addr + snd, mem.addr + compare)
        try:
            for op, rva in enumerate(RVAS[build]):
                for seed in range(2048):
                    diff = lib.CheckCommand(mem.addr + rva, op, seed)
                    assert not diff, (NAMES[op], seed, diff)
                print(NAMES[op], "2048 inputs identical", flush=True)
        finally:
            assert not lib.CommandEnd()


if __name__ == "__main__":
    main(sys.argv[1])
