"""Player, entity and dropped weapon lists and snapshot acknowledgement arrays."""
import game_mp_script as script

METHODS = [
    ("Scr_GetPlayers", 0x2CFFE0, 0x2CF680),
    ("Scr_CountPlayers", 0x2D0100, 0x2CF7A0),
    ("Scr_GetEntByNum", 0x2D0250, 0x2CF8F0),
    ("GScr_GetDroppedWeapons", 0x2E3490, 0x2E2E90),
    ("Scr_GetSnapshotIndexArray", 0x2EC780, 0x2EC620),
    ("Scr_SnapshotAcknowledged", 0x2EC900, 0x2EC7A0),
]
FUNCTIONS = script.functions(METHODS)


def main(exe):
    script.check(exe, METHODS, "game_mp_snapshot_probe.cpp", ["game_mp/g_scr_main_mp_snapshot_store.cpp"],
                 hooks=[("Format", 0x472000, 0x472CF0), ("Start", 0x51DB20, 0x51ECB0),
                        ("Append", 0x51DBA0, 0x51ED30), ("EntityId", 0x5104B0, 0x511640),
                        ("Object", 0x51D750, 0x51E8E0), ("PointerType", 0x51D600, 0x51E790),
                        ("TypeName", 0x51D570, 0x51E700), ("GetObject", 0x51D490, 0x51E620),
                        ("Lookup", 0x50C830, 0x50D9C0)],
                 data=[(0x1F04878, 0x1F028F8), (0x1EF6A00, 0x1EF4A80), (0xA53D88, 0xA51D88),
                       (0x2FFD580, 0x2FFB600), (0x2483A00, 0x2481A80)])


if __name__ == "__main__":
    import sys
    main(sys.argv[1])
