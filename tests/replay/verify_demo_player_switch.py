"""Store MP and Zombies playback setup, player switching and dolly marker time scales.

The original calls its own switch setup and interpolator. Both sides use real dvar getters. Observe the
effect resets, server checks, dvar setter, menu notification and player tagging at their call boundaries.
"""
import ctypes as C
import pathlib
import sys

import replay

# SetupForPlayerSwitch, SwitchPlayerInternal, SetupPlaybackForClient, GetInterpolatedTimeScaleForDollyCamMarker,
# UpdateCurrentSnapshot
TARGETS = {
    "t6mp_msstore": (0x5E09F0, 0x5E0B00, 0x5ED1A0, 0x5CF1A0, 0x5EEF60),
    "t6zm_msstore": (0x5E0150, 0x5E0260, 0x5ED0B0, 0x5CE770, 0x5EEE70),
}
NAMES = ("Demo_SetupForPlayerSwitch", "Demo_SwitchPlayerInternal", "Demo_SetupPlaybackForClient",
         "Demo_GetInterpolatedTimeScaleForDollyCamMarker", "Demo_UpdateCurrentSnapshot")
FUNCTIONS = [(build, f"{0x140000000 + addr:X}", name)
             for build, addresses in TARGETS.items() for addr, name in zip(addresses, NAMES)]
# EndShellShock, CG_ResetLowHealthOverlay, Com_IsDedicatedServer, Dvar_SetIntFromSource, CG_MenuShowNotify,
# Demo_TagPlayers, memcpy, atoi and atof imports
HOOKS = {
    "t6mp_msstore": (0x157E80, 0x10CB90, 0x0A9960, 0x46CDF0, 0x154FD0, 0x5DF560, 0x870AA2, 0x8A7DC0, 0x8A7DD8),
    "t6zm_msstore": (0x15AFE0, 0x10F340, 0x0A9960, 0x46DAE0, 0x157F20, 0x5DEBD0, 0x86E592, 0x8A5DC0, 0x8A5DD8),
}
# demo, demo_client, cgArray, cg_entitiesArray, cg_fov, clients, cl_maxLocalClients, com_codeTimeScale, cgsArray
GLOBALS = {
    "t6mp_msstore": (0x25A3280, 0x25A3240, 0xE53A20, 0xE4F8E0, 0xE4F8E8, 0xE61BF8, 0xE5CA9C, 0x3F81E28, 0xE53B70),
    "t6zm_msstore": (0x25A1300, 0x25A12C0, 0xE51AA0, 0xE4D960, 0xE4D968, 0xE5FC78, 0xE5AB1C, 0x3F7FEA8, 0xE51BF0),
}


def main(exe):
    build = pathlib.Path(exe).stem
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("demo_player_switch_probe.cpp", tmp,
                           ("demo/demo_player_switch.cpp", "demo/demo_camera.cpp", "universal/dvar.cpp"),
                           defines=("T6_STORE", "_WIN64"))
        lib.SwitchHook.restype = C.c_void_p
        lib.SwitchRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_void_p, C.c_uint, C.c_uint]
        lib.SwitchRun.restype = C.c_char_p
        for i, addr in enumerate(HOOKS[build]):
            (replay.hook if i < 7 else replay.set_pointer)(image, addr, lib.SwitchHook(i))
        offsets = (C.c_uint * len(GLOBALS[build]))(*GLOBALS[build])
        for op, (addr, count) in enumerate(zip(TARGETS[build], (4, 192, 120, 64, 120))):
            for seed in range(count):
                error = lib.SwitchRun(image.addr, offsets, image.addr + addr, op, seed)
                assert error is None, (build, NAMES[op], seed, error)
            print(f"{build} {NAMES[op]}: {count} cases identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
