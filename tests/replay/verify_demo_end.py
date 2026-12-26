"""Native replay of demo shutdown, footer completion and playback cleanup on MP and Zombies."""
import ctypes as C

import replay

FUNCTIONS = [("t6mp_msstore", "1405DA4C0", "Demo_End"), ("t6zm_msstore", "1405D9B30", "Demo_End")]
# In EndRun order, followed by the dvar slots.
GLOBALS = [
    (0x1425A3280, 0x142FFD580, 0x14438BBC0, 0x1426568D0, 0x140A53D88, 0x141EF91E0, 0x141EF8618,
     0x143F81E28, 0x14421181E, 0x1421ED5E8, 0x144070058, 0x14406FB00, 0x1441FCF10, 0x14438B868,
     0x1424E8DC1, 0x142155CA0, 0x142653924, 0x140A57280, 0x142121388, 0x1425A3240, 0x1425A3268,
     0x142653AC8, 0x1425A3248, 0x1425A3270, 0x1425A3260, 0x1425A3258, 0x1425A3278, 0x1425A3250, 0x1421E1CD0),
    (0x1425A1300, 0x142FFB600, 0x144389C40, 0x142654950, 0x140A51D88, 0x141EF7260, 0x141EF6698,
     0x143F7FEA8, 0x14420F89E, 0x1421EB668, 0x14406E0D8, 0x14406DB80, 0x1441FAF90, 0x1443898E8,
     0x1424E6E41, 0x142153D20, 0x1426519A4, 0x140A55280, 0x14211F408, 0x1425A12C0, 0x1425A12E8,
     0x142651B48, 0x1425A12C8, 0x1425A12F0, 0x1425A12E0, 0x1425A12D8, 0x1425A12F8, 0x1425A12D0, 0x1421DFD50),
]
HOOKS = {
    "Save": (0x5F1690, 0x5F1590), "Wait": (0x78C7C0, 0x78A300), "Real": (0x466390, 0x467080),
    "Abort": (0x5DE760, 0x5DDDD0), "Stop": (0x490320, 0x491010), "Enum": (0x46A890, 0x46B580),
    "Variant": (0x46B300, 0x46BFF0), "Integer": (0x46CDF0, 0x46DAE0), "Radius": (0x46CEF0, 0x46DBE0),
    "Shutdown": (0x399D70, 0x39A010), "Dedicated": (0x0A9960, 0x0A9960), "Post1": (0x1AEB00, 0x1B19C0),
    "Post2": (0x3A54A0, 0x3A5880),
}
IMPORTS = {"Event": (0x8A7270, 0x8A5270), "Now": (0x8A8308, 0x8A6308), "Delay": (0x8A71C0, 0x8A51C0)}


def main(exe):
    i = next(i for i, row in enumerate(FUNCTIONS) if row[0] == exe.stem)
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[exe.stem]) as mem:
        lib = replay.build("demo_end_probe.cpp", tmp,
                           ["demo/demo_end.cpp", "qcommon/com_clients.cpp", "universal/dvar.cpp"],
                           defines=("T6_STORE", "_WIN64") + (("T6_STORE_ZM",) if i else ()),
                           fakes=("Dvar_SetVariant", "Dvar_SetIntFromSource", "Dvar_SetFloatFromSource"))
        for table, install in [(HOOKS, replay.hook), (IMPORTS, replay.set_pointer)]:
            for name, pair in table.items():
                install(mem, pair[i], C.cast(getattr(lib, name), C.c_void_p).value)
        addresses = (C.c_uint64 * 30)(int(FUNCTIONS[i][1], 16), *GLOBALS[i])
        for seed in range(4096):
            result = C.c_int * (260 + 0xADC8 // 4)
            a, b = result(), result()
            lib.EndRun(addresses, seed, a)
            lib.EndRun(None, seed, b)
            if bytes(a) != bytes(b):
                pos = next(k for k in range(len(a)) if a[k] != b[k])
                raise AssertionError((seed, pos, a[pos:pos+8], b[pos:pos+8]))
