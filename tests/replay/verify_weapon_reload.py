"""Store reload, including dual-wield, fuel tanks, clip scaling and event writes."""
import ctypes as C
from pathlib import Path
import sys

import replay

# PM_ReloadClip, bg_weaponVariantDefs, player_clipSizeMultiplier, player_disableWeaponsOnVehicle.
RVAS = {
    "t6mp_msstore": (0x652E20, 0x265D3B0, 0x265CC28, 0x265CAF8),
    "t6zm_msstore": (0x650640, 0x265B430, 0x265ACA8, 0x265AB78),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[0]:X}", "PM_ReloadClip") for build, rvas in RVAS.items()]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["bgame/bg_weapons_def.cpp", "bgame/bg_weapons_util.cpp", "bgame/bg_weapons_util_store.cpp",
                   "bgame/bg_weapons_store.cpp", "bgame/bg_weapons_ammo_store.cpp", "universal/dvar.cpp"]
        lib = replay.build("weapon_reload_probe.cpp", tmp, sources, defines)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckReload.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(16384):
            failed = lib.CheckReload(image.addr, addresses, seed)
            assert not failed, (seed, "playerState_s", hex(failed - 1))


if __name__ == "__main__":
    main(sys.argv[1])
