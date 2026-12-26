"""Compare the selected preset pointers, including duplicate ids and missing defaults."""
import ctypes as ct

import replay

NAMES = ("SND_GetMaster", "SND_GetVoiceDuck", "SND_GetFutz")
# Entries, SndLocal::global_constants and defaultHash
BUILDS = {
    "t6mp_msstore": (0x56A170, 0x56A1D0, 0x56A220, 0x24A35A8, 0x24A35D0),
    "t6zm_msstore": (0x56B4D0, 0x56B530, 0x56B580, 0x24A1628, 0x24A1650),
    "t6sp_msstore": (0x4F4000, 0x4F4060, 0x4F40B0, 0x2111CA8, 0x2111CD0),
}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", name) for b, row in BUILDS.items() for name, rva in zip(NAMES, row)]
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}


def main(exe, build=None):
    build = build or exe.stem
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("snd_globals_probe.cpp", tmp, ["sound/snd_globals_store.cpp"], defines=["T6_STORE"])
        result = lib.compare(*(ct.c_void_p(mem.addr + rva) for rva in BUILDS[build]))
        if result:
            raise AssertionError(f"{build} {NAMES[result - 1]} returned a different preset")
