"""Native replay of theater player and camera commands, including nested command arguments.

Run the Store's inlined command readers against the same CmdArgs as src/qcommon/cmd.cpp. Observe the player
switch and profile DDL operations. Compare the full playback structure after editing camera markers.
"""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ("Demo_SwitchPlayer_f", "Demo_SwitchControls_f", "Demo_RepositionDollyCamMarker_f",
         "Demo_UpdateDollyCamMarkerParameters_f")
TARGETS = {
    "t6mp_msstore": (0x5D5E70, 0x5D7A60, 0x5D8C00, 0x5D8D20),
    "t6zm_msstore": (0x5D54E0, 0x5D70D0, 0x5D8270, 0x5D8390),
}
FUNCTIONS = [(build, f"{0x140000000 + addr:X}", name)
             for build, addresses in TARGETS.items() for addr, name in zip(addresses, NAMES)]
# Demo_SwitchPlayer, DDL_Lookup_MoveTo, DDL_Buffer_ReadBits, Store_SetProfileInt, atoi and atof imports
HOOKS = {
    "t6mp_msstore": (0x5E0D30, 0x520FC0, 0x5202C0, 0x3370E0, 0x8A7DC0, 0x8A7DD8),
    "t6zm_msstore": (0x5E0490, 0x522150, 0x521450, 0x337760, 0x8A5DC0, 0x8A5DD8),
}
# demo, demo_enableDollyCam, demo_dollycamMarkerTimeScaleMode, demo_dollycamMarkerTimeScaleValue,
# primaryLocalClient, clientGameStates, store_profileRootState, store_profileBuffers
GLOBALS = {
    "t6mp_msstore": (0x25A3280, 0x2653AE0, 0x2653AF8, 0x2656700, 0xA53D88, 0x1EF91E0, 0x3EC46B0, 0x3EC42B8),
    "t6zm_msstore": (0x25A1300, 0x2651B60, 0x2651B78, 0x2654780, 0xA51D88, 0x1EF7260, 0x3EC2730, 0x3EC2338),
}


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("demo_player_commands_probe.cpp", tmp,
                           ("demo/demo_player_commands.cpp", "qcommon/cmd.cpp", "qcommon/com_clients.cpp",
                            "universal/dvar.cpp"), defines=("T6_STORE", "_WIN64"))
        lib.CommandHook.restype = C.c_void_p
        lib.CommandRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_void_p, C.c_uint, C.c_uint]
        lib.CommandRun.restype = C.c_char_p
        for i, addr in enumerate(HOOKS[build]):
            (replay.hook if i < 4 else replay.set_pointer)(image, addr, lib.CommandHook(i))
        offsets = (C.c_uint * len(GLOBALS[build]))(*GLOBALS[build])
        for op, (addr, cases) in enumerate(zip(TARGETS[build], (36, 144, 48, 96))):
            for seed in range(cases):
                error = lib.CommandRun(image.addr, offsets, image.addr + addr, op, seed)
                assert error is None, (build, NAMES[op], seed, error)
            print(f"{build} {NAMES[op]}: {cases} cases identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
