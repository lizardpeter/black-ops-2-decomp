"""Player view movement, link angles, trajectory and event replication in Store MP and Zombies."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["BG_CalculateViewMovement_VerticalBobFactor", "BG_CalculateViewMovement_HorizontalBobFactor",
         "BG_GetPlayerViewOrigin", "BG_ApplyLinkAngles", "BG_PlayerToEntitySetTrajectory",
         "BG_PlayerToEntityProcessEvents_Internal"]
# Functions, packed trigonometry, atan2f import, sinf stub, AddLeanToPosition, pmoveHandlers, dvars.
RVAS = {
    "t6mp_msstore": (0x6602A0, 0x660470, 0x621AA0, 0x621C10, 0x620760, 0x6201F0,
                     0x890DA3, 0x890D60, 0x8A7F60, 0x870BC8, 0x472FE0, 0xA57B60,
                     0x265CCE8, 0x265CB48, 0x265CAF0, 0x265CB08, 0x265CC40, 0x265A8A0, 0x265CCE0, 0x265C9F0,
                     0x265CB30, 0x265CF30),
    "t6zm_msstore": (0x65D990, 0x65DB60, 0x621300, 0x621470, 0x61FFC0, 0x61FA50,
                     0x88E893, 0x88E850, 0x8A5F60, 0x86E6B8, 0x473CD0, 0xA55B60,
                     0x265AD68, 0x265ABC8, 0x265AB70, 0x265AB88, 0x265ACC0, 0x2658920, 0x265AD60, 0x265AA70,
                     0x265ABB0, 0x265AFB0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["bgame/bg_misc_store.cpp", "bgame/bg_weapons_view_store.cpp", "universal/com_math.cpp",
                   "universal/com_rotation_store.cpp", "universal/com_anglevectors_store.cpp", "universal/dvar.cpp"]
        lib = replay.build("player_view_probe.cpp", tmp, sources, defines)
        replay.set_pointer(image, rvas[8], C.cast(lib.HostAtan, C.c_void_p).value)
        replay.hook(image, rvas[9], C.cast(lib.HostSin, C.c_void_p).value)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckView.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(32768):
            failed = lib.CheckView(image.addr, addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
