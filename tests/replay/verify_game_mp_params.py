"""Store bonus-card validation and means-of-death script parameter lookup."""
import ctypes as C
from pathlib import Path

import replay

NAMES = ["IsBonusCardItemActive", "G_MeansOfDeathFromScriptParam"]
# Functions, svs.clients, TU12 dvar, modNames, string table, script error index and terminal flag.
RVAS = {"t6mp_msstore": (0x2E7B40, 0x287BB0, 0x2FFE118, 0x1F049C8, 0x8F03E0, 0x2275610, 0x2483E18, 0x2483F1A),
        "t6zm_msstore": (0x2E7610, 0x2861E0, 0x2FFC198, 0x1F02A48, 0x8EE3E0, 0x2273690, 0x2481E98, 0x2481F9A)}
HOOKS = {"t6mp_msstore": (0x2E79F0, 0x51CDD0, 0x472000, 0x51DD10, 0x513010),
         "t6zm_msstore": (0x2E74C0, 0x51DF60, 0x472CF0, 0x51EEA0, 0x5141A0)}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name)
             for build, rvas in RVAS.items() for rva, name in zip(rvas, NAMES)]


def main(exe):
    build = Path(exe).stem
    defines = ("T6_STORE", "T6_STORE_ZM") if build == "t6zm_msstore" else ("T6_STORE",)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as image:
        sources = ["game_mp/g_scr_main_mp_loadout_store.cpp", "game_mp/g_combat_mp_store.cpp", "universal/dvar.cpp"]
        lib = replay.build("game_mp_params_probe.cpp", tmp, sources, defines)
        hooks = (lib.Restricted, lib.ConstString, lib.Format, lib.Message, lib.Error)
        for address, hook in zip(HOOKS[build], hooks):
            replay.hook(image, address, C.cast(hook, C.c_void_p).value)
        rvas = (C.c_uint * len(RVAS[build]))(*RVAS[build])
        for check in (lib.CheckCard, lib.CheckDeath):
            check.argtypes = [C.c_void_p, C.POINTER(C.c_uint)]
            result = check(image.addr, rvas)
            assert result == 0, (check.__name__, result)


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
