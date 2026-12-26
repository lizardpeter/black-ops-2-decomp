"""Compare all seven glass damage parameters, including the default means of death."""
import game_mp_script as script

METHODS = [
    ("GScr_GlassRadiusDamage", 0x2DF350, 0x2DEC10),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_glass_probe.cpp", ["game_mp/g_scr_main_mp_glass_store.cpp"],
                 hooks=[("Means", 0x287BB0, 0x2861E0), ("Damage", 0x5C1620, 0x5C0430)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
