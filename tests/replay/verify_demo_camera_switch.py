"""Replay theater camera mode changes and the mode tests in both Store clients.

Observe the angle conversions, shellshock, dolly marker UI, paused-view resets and marker errors. The original
and source versions each perform their own playback and pause checks. Zombies alone restores the preceding
dolly marker before switching out of a dolly segment.
"""
import ctypes as C
import pathlib
import sys

import replay

NAMES = ("Demo_IsThirdPersonCamera", "Demo_IsAnyFreeMoveCamera", "Demo_SwitchCameraMode", "Demo_SwitchFreeCamMode")
TARGETS = {
    "t6mp_msstore": (0x5CF090, 0x5CF0D0, 0x5CEC10, 0x5CEDB0),
    "t6zm_msstore": (0x5CE660, 0x5CE6A0, 0x5CE0B0, 0x5CE250),
}
FUNCTIONS = [(build, f"{0x140000000 + addr:X}", name)
             for build, addresses in TARGETS.items() for addr, name in zip(addresses, NAMES)]
# AxisToAngles, EndShellShock, Demo_UpdateDollyCamMarkerWindowVisibility, IK_ResetTime, Flame_Reset,
# Demo_ClearGhostDollyCam, Demo_Error, vectoangles and the atoi import
HOOKS = {
    "t6mp_msstore": (0x462D70, 0x157E80, 0x5F7260, 0x4E9C20, 0x4FF230, 0x5D1A20, 0x5F8230, 0x461020, 0x8A7DC0),
    "t6zm_msstore": (0x463A60, 0x15AFE0, 0x5F7160, 0x4EA9C0, 0x500380, 0x5D0FF0, 0x5F8130, 0x461D10, 0x8A5DC0),
}
# demo, cgArray, clients, cl_maxLocalClients, demo_pause, demo_enableDollyCam
GLOBALS = {
    "t6mp_msstore": (0x25A3280, 0xE53A20, 0xE61BF8, 0xE5CA9C, 0x25A3268, 0x2653AE0),
    "t6zm_msstore": (0x25A1300, 0xE51AA0, 0xE5FC78, 0xE5AB1C, 0x25A12E8, 0x2651B60),
}


def main(exe):
    build = pathlib.Path(exe).stem
    defines = ["_WIN64", "T6_STORE"]
    if build == "t6zm_msstore":
        defines.append("T6_STORE_ZM")
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("demo_camera_switch_probe.cpp", tmp,
                           ("demo/demo_camera_switch.cpp", "demo/demo_camera.cpp", "demo/demo_common.cpp",
                            "demo/demo_playback.cpp", "demo/demo_party_store.cpp", "universal/dvar.cpp"),
                           defines=defines)
        lib.CameraHook.restype = C.c_void_p
        lib.CameraRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_void_p, C.c_uint, C.c_uint]
        lib.CameraRun.restype = C.c_char_p
        for i, addr in enumerate(HOOKS[build]):
            (replay.hook if i < 8 else replay.set_pointer)(image, addr, lib.CameraHook(i))
        offsets = (C.c_uint * len(GLOBALS[build]))(*GLOBALS[build])
        for op, (addr, cases) in enumerate(zip(TARGETS[build], (12, 12, 108, 216))):
            for seed in range(cases):
                error = lib.CameraRun(image.addr, offsets, image.addr + addr, op, seed)
                assert error is None, (build, NAMES[op], seed, error)
            print(f"{build} {NAMES[op]}: {cases} cases identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
