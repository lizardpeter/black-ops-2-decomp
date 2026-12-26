"""Vehicle seat, radius and damage queries in both Store multiplayer builds."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["VEH_GetNextSeat", "VEH_GetRadius", "VEH_IsImmune", "VEH_IsSeatOccupied", "VEH_GetSeatToEnter"]
# Functions, bg_vehicleDefs, bg_weaponVariantDefs, vehLocationalVehicleSeatEntry, Com_Error, G_DObjGetWorldBoneIndexPos
RVAS = {
    "t6mp_msstore": (0x31B9C0, 0x31D570, 0x327BB0, 0x31CD30, 0x31CEC0, 0x265D0B0, 0x265D3B0, 0x265A868, 0x39AEB0, 0x309B70),
    "t6zm_msstore": (0x31C090, 0x31DC40, 0x328280, 0x31D400, 0x31D590, 0x265B130, 0x265B430, 0x26588E8, 0x39B150, 0x309EE0),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("vehicle_seats_probe.cpp", tmp, ["game/g_vehicle_store.cpp", "game/g_vehicle_script_cmd_store.cpp"], defines)
        replay.hook(image, rvas[8], C.cast(lib.ErrorHook, C.c_void_p).value)
        replay.hook(image, rvas[9], C.cast(lib.BoneHook, C.c_void_p).value)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckVehicle.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(16384):
            failed = lib.CheckVehicle(replay.base_of(image), addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
