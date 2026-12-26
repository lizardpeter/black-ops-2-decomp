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


# Read and validate, bank directory, stream handles, UTF-8, attribute and memset imports, then the four path callees.
HEADERS = {
    "t6mp_msstore": (0x562F40, 0x563190, 0x3ED0580, 0x20B58B0, 0x8A72B8, 0x8A72B0, 0x8A79E0,
                     0x472000, 0x471EC0, 0x474440, 0x3B7370),
    "t6zm_msstore": (0x5642A0, 0x5644F0, 0x3ECE600, 0x20B3930, 0x8A52B8, 0x8A52B0, 0x8A59E0,
                     0x472CF0, 0x472BB0, 0x475130, 0x3B76B0),
    "t6sp_msstore": (0x4ED070, 0x4ED280, 0x3D08B00, 0x1C4DBA0, 0x738270, 0x738268, 0x7389D0,
                     0x401430, 0x4012F0, 0x402F20, 0x376740),
}
FUNCTIONS += [(b, f"{0x140000000 + rva:X}", name) for b, row in HEADERS.items()
              for name, rva in zip(("SND_StartHeaderRead", "SND_HeaderCheck"), row)]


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
        header_read, check, directory, files = (ct.c_void_p(mem.addr + rva) for rva in HEADERS[build][:4])
        for rva, hook in zip(HEADERS[build][4:7], (lib.convert_hook, lib.attributes_hook, lib.clear_hook)):
            replay.set_pointer(mem, rva, ct.cast(hook, ct.c_void_p).value)
        for rva, hook in zip(HEADERS[build][7:], (lib.format_hook, lib.sprintf_hook, lib.path_hook, lib.open_hook)):
            replay.hook(mem, rva, ct.cast(hook, ct.c_void_p).value)
        for fn, args in ((lib.allocate, (sb, allocate)), (lib.reads, (sb, read, callback)), (lib.errors, (sb, error)),
                         (lib.header_reads, (sb, header_read, callback, directory)), (lib.validate, (files, check))):
            result = fn(*args)
            if result:
                raise AssertionError(f"{build}: {fn.__name__} failed ({result})")
