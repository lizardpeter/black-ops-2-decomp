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

NAMES = ["BG_StringCopy", "BG_AdvanceTrace", "BG_PlayerWeaponQuickReload", "BG_GetFirstAvailableOffhand",
         "BG_TakeHeldWeapon", "BG_UsingVariableZoomWeapon", "PM_GetWeaponOnVehicleReloadTime", "BG_IsQuickSwitch",
         "BG_GetWeaponIdleSpeed", "BG_IncrementWeaponMovementIdleTime"]
# Ten functions, bg_weaponVariantDefs, bg_weaponAttachmentDefault, bg_weaponOffscreenReloadScale.
INVENTORY = {
    "t6mp_msstore": (0x1250D0, 0x644790, 0x644470, 0x644930, 0x644AC0, 0x646920, 0x646F40, 0x647C10, 0x64F2E0,
                     0x64F340, 0x265D3B0, 0x265DBB0, 0x265CA38),
    "t6zm_msstore": (0x127710, 0x642340, 0x642020, 0x6424E0, 0x642660, 0x644520, 0x644B40, 0x645810, 0x64CBD0,
                     0x64CC30, 0x265B430, 0x265BC30, 0x265AAB8),
}
FUNCTIONS += [(build, f"{0x140000000 + rva:X}", name)
              for build, rvas in INVENTORY.items() for rva, name in zip(rvas, NAMES)]


SIGHT_NAMES = ["PM_IsAdsAllowed", "PM_UpdateAimDownSightFlag", "PM_UpdateScopeZoom", "BG_SwitchWeaponsIfEmpty",
               "PM_Weapon_AllowReload", "BG_CalcVehicleTurretWeaponPosOffset"]
# Functions, weapon table, movement handlers, zoom and clip dvars, default attachment, sinf and powf.
SIGHT = {
    "t6mp_msstore": (0x645230, 0x6453C0, 0x6454E0, 0x648400, 0x648FC0, 0x6518A0, 0x265D3B0, 0xA57B60, 0xD78650,
                     0x265CC28, 0x265DBB0, 0x870BC8, 0x892CF0),
    "t6zm_msstore": (0x642DD0, 0x642F60, 0x643080, 0x646000, 0x646B60, 0x64F0C0, 0x265B430, 0xA55B60, 0xD766D0,
                     0x265ACA8, 0x265BC30, 0x86E6B8, 0x8907E0),
}
FUNCTIONS += [(build, f"{0x140000000 + rva:X}", name)
              for build, rvas in SIGHT.items() for rva, name in zip(rvas, SIGHT_NAMES)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["bgame/bg_weapons_def.cpp", "bgame/bg_weapons_util.cpp", "bgame/bg_weapons_util_store.cpp",
                   "bgame/bg_weapons_store.cpp", "bgame/bg_weapons_ammo_store.cpp", "universal/dvar.cpp"]
        lib = replay.build("weapon_reload_probe.cpp", tmp, sources, defines)
        sight = (C.c_uint * len(SIGHT[build]))(*SIGHT[build])
        for rva, hook in zip(sight[11:], (lib.HostSin, lib.HostPow)):
            replay.hook(image, rva, C.cast(hook, C.c_void_p).value)
        lib.CheckSight.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(32768):
            failed = lib.CheckSight(image.addr, sight, seed)
            assert not failed, (SIGHT_NAMES[failed - 1], seed)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckReload.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(16384):
            failed = lib.CheckReload(image.addr, addresses, seed)
            assert not failed, (seed, "playerState_s", hex(failed - 1))
        inventory = (C.c_uint * len(INVENTORY[build]))(*INVENTORY[build])
        lib.CheckInventory.argtypes = lib.CheckReload.argtypes
        for seed in range(16384):
            failed = lib.CheckInventory(image.addr, inventory, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
