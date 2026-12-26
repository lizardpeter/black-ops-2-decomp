"""Store mantle gates, charge-shot release, overheating and firing decisions."""
import ctypes as C
from pathlib import Path
import sys

import replay

NAMES = ["Mantle_IsWeaponEquipped", "ShouldFireChargeShotWeapon", "BG_PlayerWeaponOverheating",
         "BG_PlayerWeaponOverheatPercent", "BG_PlayerWeaponOverheatUpdate", "PM_Weapon_ShouldBeFiring"]
# Functions, weapon variants, then the dvars in weapon_firing_probe.cpp's globals order.
RVAS = {
    "t6mp_msstore": (0x61B8C0, 0x645DC0, 0x646A40, 0x646AC0, 0x646B30, 0x64B480, 0x265D3B0,
                     0x265CBB8, 0x265CA00, 0x265CA18, 0x265CBB0, 0x265CD00, 0x43B1F88, 0x265C978, 0x265CDA8),
    "t6zm_msstore": (0x61B110, 0x6439A0, 0x644640, 0x6446C0, 0x644730, 0x649040, 0x265B430,
                     0x265AC38, 0x265AA80, 0x265AA98, 0x265AC30, 0x265AD80, 0x43B0008, 0x265A9F8, 0x265AE28),
}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


TRANSITIONS = ["PM_Weapon_MeleeEnd", "PM_Weapon_CheckForDeployRiotshield", "PM_Weapon_OffHandPrepare",
               "PM_Weapon_CheckForGrenadeThrowCancel", "PM_Detonate", "Sprint_State_Raise", "Sprint_State_Drop",
               "Crawl_Set_Direction", "Dtp_State_Loop"]
# Functions, weapon variants, perk_sprintRecoveryMultiplier, default attachment, BG_AnimScriptEvent.
STATES = {
    "t6mp_msstore": (0x64CCA0, 0x64D740, 0x64D9A0, 0x64E330, 0x64E4E0, 0x64E590, 0x64E6A0, 0x64EA10, 0x64EED0,
                     0x265D3B0, 0x265CFF8, 0x265DBB0, 0x60AD50),
    "t6zm_msstore": (0x64A3F0, 0x64AE80, 0x64B0E0, 0x64BC20, 0x64BDD0, 0x64BE80, 0x64BF90, 0x64C300, 0x64C7C0,
                     0x265B430, 0x265B078, 0x265BC30, 0x60A540),
}
FUNCTIONS += [(build, f"{0x140000000 + rva:X}", name)
              for build, rvas in STATES.items() for rva, name in zip(rvas, TRANSITIONS)]


def main(exe):
    build = Path(exe).stem
    rvas = RVAS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["bgame/bg_weapons_def.cpp", "bgame/bg_weapons_util.cpp", "bgame/bg_weapons_util_store.cpp",
                   "bgame/bg_weapons_store.cpp", "bgame/bg_weapons_ammo_store.cpp", "bgame/bg_mantle_store.cpp",
                   "bgame/bg_perks_store.cpp", "universal/dvar.cpp"]
        lib = replay.build("weapon_firing_probe.cpp", tmp, sources, defines)
        states = (C.c_uint * len(STATES[build]))(*STATES[build])
        replay.hook(image, states[12], C.cast(lib.AnimHook, C.c_void_p).value)
        lib.CheckTransitions.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(32768):
            failed = lib.CheckTransitions(image.addr, states, seed)
            assert not failed, (TRANSITIONS[failed - 1], seed)
        addresses = (C.c_uint * len(rvas))(*rvas)
        lib.CheckFiring.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint]
        for seed in range(65536):
            failed = lib.CheckFiring(image.addr, addresses, seed)
            assert not failed, (NAMES[failed - 1], seed)


if __name__ == "__main__":
    main(sys.argv[1])
