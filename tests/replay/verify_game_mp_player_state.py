"""Player state commands, including the not-an-entity and not-a-player error paths."""
import ctypes as C
from pathlib import Path

import replay

METHODS = [
    ("PlayerCmd_setPlayerRenderOptions", 0x26D050, 0x26BA60),
    ("PlayerCmd_forceOffhandEnd", 0x26EEF0, 0x26D900),
    ("PlayerCmd_setCurrentWeaponSpinLerp", 0x26F220, 0x26DC30),
    ("PlayerCmd_SetVelocity", 0x271750, 0x270160),
    ("PlayerCmd_sprintUpRequired", 0x273540, 0x271F50),
    ("PlayerCmd_PlayerKnockback", 0x2799D0, 0x2784E0),
    ("PlayerCmd_setEnterTime", 0x27D510, 0x27B8C0),
    ("PlayerCmd_SetClientThirdPerson", 0x27E000, 0x27C3B0),
    ("PlayerCmd_FreezeControls", 0x27EB00, 0x27CEB0),
    ("PlayerCmd_FreezeControlsAllowLook", 0x27EBD0, 0x27CF80),
    ("PlayerCmd_DisableUsability", 0x27EDD0, 0x27D180),
    ("PlayerCmd_EnableUsability", 0x27EE70, 0x27D220),
    ("PlayerCmd_DisableWeapons", 0x27EF10, 0x27D2C0),
    ("PlayerCmd_EnableWeapons", 0x27EFF0, 0x27D3A0),
    ("PlayerCmd_DisableOffhandWeapons", 0x27F090, 0x27D440),
    ("PlayerCmd_EnableOffhandWeapons", 0x27F130, 0x27D4E0),
    ("PlayerCmd_DisableWeaponCycling", 0x27F1D0, 0x27D580),
    ("PlayerCmd_EnableWeaponCycling", 0x27F270, 0x27D620),
    ("PlayerCmd_ResetSpreadOverride", 0x280400, 0x27E7B0),
    ("PlayerCmd_EndLocationSelection", 0x281330, 0x27F6E0),
    ("PlayerCmd_ClearPerks", 0x2825E0, 0x280990),
    ("PlayerCmd_EnableInvulnerability", 0x282690, 0x280A40),
    ("PlayerCmd_DisableInvulnerability", 0x282740, 0x280AF0),
    ("PlayerCmd_WeaponLockFree", 0x282FC0, 0x281600),
    ("PlayerCmd_WeaponLockTargetTooClose", 0x2830A0, 0x2816E0),
    ("PlayerCmd_WeaponLockNoClearance", 0x283170, 0x2817B0),
    ("PlayerCmd_LinkGuidedMissileCamera", 0x2836E0, 0x281D20),
    ("PlayerCmd_UnlinkGuidedMissileCamera", 0x2837A0, 0x281DE0),
    ("PlayerCmd_GPSJammerActive", 0x283860, 0x281EA0),
    ("PlayerCmd_GPSJammerInactive", 0x283910, 0x281F50),
    ("PlayerCmd_DualGrenadesActive", 0x2839C0, 0x282000),
    ("PlayerCmd_DualGrenadesInactive", 0x283A70, 0x2820B0),
    ("PlayerCmd_SpawnProtectionActive", 0x283B20, 0x282160),
    ("PlayerCmd_SpawnProtectionInactive", 0x283BD0, 0x282210),
    ("PlayerCmd_SetPlacementHint", 0x284A20, 0x283060),
]
# Column, g_entities, Scr_GetInt, Scr_GetFloat, Scr_GetVector, va, Scr_SetErrorMessage and Scr_ErrorInternal.
TARGETS = {
    "t6mp_msstore": (1, 0x1DEB320, 0x51C9A0, 0x51CCE0, 0x51D0D0, 0x472000, 0x51DD10, 0x513010),
    "t6zm_msstore": (2, 0x1DE93A0, 0x51DB30, 0x51DE70, 0x51E260, 0x472CF0, 0x51EEA0, 0x5141A0),
}
FUNCTIONS = [(build, f"{0x140000000 + row[args[0]]:X}", row[0])
             for build, args in TARGETS.items() for row in METHODS]


def main(exe):
    build = Path(exe).stem
    column, entities, *hooks = TARGETS[build]
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        lib = replay.build("game_mp_player_state_probe.cpp", tmp, ["game_mp/g_client_script_cmd_mp_player_state_store.cpp"], defines)
        for addr, hook in zip(hooks, (lib.Integer, lib.Number, lib.Vector, lib.Format, lib.Message, lib.Error)):
            replay.hook(image, addr, C.cast(hook, C.c_void_p).value)
        lib.CheckPlayer.argtypes = [C.c_void_p, C.c_uint, C.POINTER(C.c_uint)]
        rvas = (C.c_uint * len(METHODS))(*(row[column] for row in METHODS))
        result = lib.CheckPlayer(image.addr, entities, rvas)
        assert not result, (build, METHODS[result // 1000 - 1][0], result % 1000)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
