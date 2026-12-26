"""Replay yes/no, enum, multi and profile menu input, comparing dvar and profile calls."""
import ctypes as C
import sys
from pathlib import Path

import replay

NAMES = ("Item_YesNo_HandleKey", "Item_DvarEnum_HandleKey", "Item_Multi_HandleKey", "Item_ProfileMulti_HandleKey")
RVAS = {
    "t6mp_msstore": (0x422F90, 0x423900, 0x423260, 0x4235C0),
    "t6zm_msstore": (0x4242B0, 0x424C20, 0x424580, 0x4248E0),
    "t6sp_msstore": (0, 0x3B5290, 0x3B4C30, 0x3B4F50),
}
# clientGameStates, rect, enum index, find, value, set, register, set by name, profile get and set, va, atoi, atof.
HOOKS = {
    "t6mp_msstore": (0x1EF91E0, 0x418210, 0x423140, 0x46B8B0, 0x46A6A0, 0x46D3E0, 0x46CA30, 0,
                     0x337460, 0x337600, 0x472000, 0x8A7DC0, 0x8A7DD8),
    "t6zm_msstore": (0x1EF7260, 0x419530, 0x424460, 0x46C5A0, 0x46B390, 0x46E0D0, 0x46D720, 0,
                     0x337AE0, 0x337C80, 0x472CF0, 0x8A5DC0, 0x8A5DD8),
    "t6sp_msstore": (0x1C14EE8, 0x3A98E0, 0x3B4B10, 0x3FB010, 0x3F9E00, 0, 0, 0x3FC580,
                     0x2ECEA0, 0x2ED040, 0x401430, 0, 0x738D08),
}
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}
FUNCTIONS = [(build, f"{0x140000000 + rva:X}", name) for build, row in RVAS.items()
             for name, rva in zip(NAMES, row, strict=True) if rva]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        sources = ["ui/ui_choice_input_store.cpp", "qcommon/com_clients.cpp", "universal/dvar.cpp", "universal/q_shared.cpp"]
        lib = replay.build("ui_choice_input_probe.cpp", tmp, sources, defines, fakes=["va"])
        lib.ChoiceHook.restype = C.c_void_p
        lib.CheckChoice.argtypes = [C.c_void_p, C.c_void_p, C.c_uint, C.c_uint]
        states, *hooks = HOOKS[build]
        for i, hook in enumerate(hooks):
            if hook:
                (replay.set_pointer if i >= 10 else replay.hook)(mem, hook, lib.ChoiceHook(i))
        for op, rva in enumerate(RVAS[build]):
            if rva:
                for seed in range(8192):
                    diff = lib.CheckChoice(mem.addr + rva, mem.addr + states, op, seed)
                    assert not diff, (NAMES[op], seed, diff)
                print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
