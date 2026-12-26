"""Store local client lookups, gamepad axis mapping and menu button events."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["Com_LocalClient_GetControllerIndex", "Com_LocalClient_GetNetworkID", "Com_LocalClients_GetPrimary",
         "Com_LocalClient_IsPrimary", "Com_LocalClients_NoneBeingUsed", "Com_ControllerIndex_GetLocalClientNum",
         "Com_ControllerIndexes_GetPrimary", "CL_GamepadAxisValue", "CL_GamepadGenerateAPad", "CL_GamepadEvent"]
# Functions, clientGameStates, primaryLocalClient, gaGlobs, s_gamePads, connection state, clock initialization,
# CL_GamepadButtonEvent and the timeGetTime import.
RVAS = {
    "t6mp_msstore": (0x3942B0, 0x3942D0, 0x3942F0, 0x394300, 0x3945F0, 0x394630, 0x394670, 0x1A2C30, 0x1A29B0, 0x1A2B50,
                     0x1EF91E0, 0xA53D88, 0x3C26260, 0x420D5A0, 0xE61798, 0x449E974, 0x1A2CE0, 0x8A7BA0),
    "t6zm_msstore": (0x394680, 0x3946A0, 0x3946C0, 0x3946D0, 0x3949C0, 0x394A00, 0x394A40, 0x1A5AA0, 0x1A5820, 0x1A59C0,
                     0x1EF7260, 0xA51D88, 0x3C242E0, 0x420B620, 0xE5F818, 0x449CA04, 0x1A5B50, 0x8A5BA0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("client_gamepad_probe.cpp", tmp, ["qcommon/com_clients.cpp", "client/cl_gamepad_store.cpp"], defines)
        replay.hook(image, rvas[16], C.cast(lib.ButtonHook, C.c_void_p).value)
        replay.set_pointer(image, rvas[17], C.cast(lib.TimeHook, C.c_void_p).value)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckPad.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(16384):
            failed = lib.CheckPad(replay.base_of(image), addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
