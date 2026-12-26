"""Compare sound-bank read requests and their error paths on each Store executable."""
import ctypes as ct

import replay
from verify_snd_bank import HASHES

NAMES = ("SND_AllocateEntries", "SND_StartTocRead", "SND_BankLoadError")
# Functions, g_sb and the bank callback. Then the five callees in HOOKS order.
BUILDS = {
    "t6mp_msstore": (0x561760, 0x563510, 0x563680, 0x250C780, 0x562EF0,
                     0x3B7700, 0x3B7650, 0x56F720, 0x56FA10, 0x39AEB0),
    "t6zm_msstore": (0x562AC0, 0x564870, 0x5649E0, 0x250A800, 0x564250,
                     0x3B7A40, 0x3B7990, 0x570A80, 0x570D70, 0x39B150),
    "t6sp_msstore": (0x4EBA40, 0x4ED600, 0x4ED770, 0x2176E80, 0x4ED020,
                     0x376AD0, 0x376A20, 0x4F9580, 0x4F9920, 0x363490),
}
HOOKS = ("request_hook", "close_hook", "notify_hook", "push_hook", "error_hook")
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", name) for b, row in BUILDS.items() for name, rva in zip(NAMES, row)]


def main(exe, build=None):
    build = build or exe.stem
    defines = ["T6_STORE", "__declspec(x)=", "__int64=long long"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("snd_bank_io_probe.cpp", tmp, ["sound/snd_bank_load_store.cpp"], defines=defines)
        for rva, hook in zip(BUILDS[build][5:], HOOKS):
            replay.hook(mem, rva, ct.cast(getattr(lib, hook), ct.c_void_p).value)
        allocate, read, error, sb, callback = (ct.c_void_p(mem.addr + rva) for rva in BUILDS[build][:5])
        for fn, args in ((lib.allocate, (sb, allocate)), (lib.reads, (sb, read, callback)), (lib.errors, (sb, error))):
            result = fn(*args)
            if result:
                raise AssertionError(f"{build}: {fn.__name__} failed ({result})")
