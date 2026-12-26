"""Demo_IsEnabled for all session and game mode bits, including combinations of them."""
import ctypes as C
import itertools
import pathlib
import sys

import replay

# Demo_IsEnabled, sSessionModeState, sGameModeState, demo_enabled, demo_recordPrivateMatch,
# G_ExitAfterConnectPaths and the atoi import slot.
ADDRESSES = {
    "t6mp_msstore": (0x5D9D10, 0x3ED9A14, 0x3ED8224, 0x2656718, 0x2656728, 0x297EB0, 0x8A7DC0),
    "t6zm_msstore": (0x5D9380, 0x3ED7A94, 0x3ED62A4, 0x2654798, 0x26547A8, 0x2963C0, 0x8A5DC0),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "Demo_IsEnabled") for build, rvas in ADDRESSES.items()]


def main(exe):
    build = pathlib.Path(exe).stem
    rvas = ADDRESSES[build]
    addresses = (C.c_uint * len(rvas))(*rvas)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_enabled_probe.cpp", tmp, ["demo/demo_enabled_store.cpp",
                           "qcommon/com_sessionmodes.cpp", "universal/dvar.cpp"])
        lib.EnabledRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_bool, *([C.c_int] * 4)]
        replay.hook(mem, rvas[5], C.cast(lib.EnabledExit, C.c_void_p).value)
        replay.set_pointer(mem, rvas[6], C.cast(lib.EnabledAtoi, C.c_void_p).value)
        cases = itertools.product((False, True), range(32), range(128), range(5), range(5))
        for n, args in enumerate(cases, 1):
            original = lib.EnabledRun(replay.base_of(mem), addresses, *args)
            recovered = lib.EnabledRun(None, addresses, *args)
            assert original == recovered, (args, original, recovered)
        print(f"{build} Demo_IsEnabled: {n} decisions and path-check call counts identical")


if __name__ == "__main__":
    main(sys.argv[1])
