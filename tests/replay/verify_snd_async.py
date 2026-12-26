"""Replay SND_PossiblyUpdate and its inlined millisecond clock on every Store executable."""
import ctypes as ct

import replay

# SND_PossiblyUpdate, timeGetTime IAT, dedicated, error, submit, then the fields of the probe's State.
BUILDS = {
    "t6mp_msstore": (0x56DF00, 0x8A7BA0, 0xA9960, 0x39AEB0, 0x4687D0, 0x24A3584, 0x24A3580, 0x21E2464,
                     0x4264A04, 0x42645E4, 0x21E448C, 0x449E974, 0xA56F40),
    "t6zm_msstore": (0x56F260, 0x8A5BA0, 0xA9960, 0x39B150, 0x4694C0, 0x24A1604, 0x24A1600, 0x21E04E4,
                     0x4262A84, 0x4262664, 0x21E250C, 0x449CA04, 0xA54F40),
    "t6sp_msstore": (0x4F7ED0, 0x738AE0, 0, 0x363490, 0x3F7950, 0x2111C84, 0x2111C80, 0xBCDC19,
                     0x402F5DC, 0x402F5D8, 0x1D55FD8, 0x4138A84, 0x8A51E0),
}
FUNCTIONS = [(b, f"{0x140000000 + row[0]:X}", "SND_PossiblyUpdate") for b, row in BUILDS.items()]
COMMANDS = {"t6mp_msstore": (0x56E230, 0x24E6DB8), "t6zm_msstore": (0x56F590, 0x24E4E38),
            "t6sp_msstore": (0x4F81F0, 0x21554B8)}
FUNCTIONS += [(b, f"{0x140000000 + row[0]:X}", "SND_CommandPeek") for b, row in COMMANDS.items()]
NOTIFICATIONS = {"t6mp_msstore": (0x56FA70, 0x24EDDD8), "t6zm_msstore": (0x570DD0, 0x24EBE58),
                 "t6sp_msstore": (0x4F9980, 0x215C4D8)}
FUNCTIONS += [(b, f"{0x140000000 + row[0]:X}", "SND_NotifyPeek") for b, row in NOTIFICATIONS.items()]
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}


def main(exe, build=None):
    build = build or exe.stem
    entry, clock, dedicated, error, submit, *fields = BUILDS[build]
    defines = ["T6_STORE", "__declspec(x)=", "__int64=long long"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("snd_async_probe.cpp", tmp, ["sound/snd_public_async_store.cpp", "win32/win_shared.cpp"],
                           defines=defines)
        replay.set_pointer(mem, clock, ct.cast(lib.clock_hook, ct.c_void_p).value)
        for rva, hook in ((dedicated, lib.dedicated_hook), (error, lib.error_hook), (submit, lib.submit_hook)):
            if rva:
                replay.hook(mem, rva, ct.cast(hook, ct.c_void_p).value)
        state = (ct.c_void_p * len(fields))(*(mem.addr + f for f in fields))
        for flags in range(64):
            for minimum in (-1, 0, 15, 0x7FFFFFFF):
                for gap in (-0x80000000, -1, 0, 1, 14, 15, 16, 0x7FFFFFFF):
                    if lib.compare(state, ct.c_void_p(mem.addr + entry), flags, minimum, ct.c_uint(200 + gap), 100):
                        raise AssertionError(f"{build}: {flags=} {minimum=} {gap=}")
        peek, queue = COMMANDS[build]
        if lib.peek_commands(ct.c_void_p(mem.addr + peek), ct.c_void_p(mem.addr + queue)):
            raise AssertionError(f"{build}: SND_CommandPeek")
        peek, queue = NOTIFICATIONS[build]
        if lib.peek_notifications(ct.c_void_p(mem.addr + peek), ct.c_void_p(mem.addr + queue)):
            raise AssertionError(f"{build}: SND_NotifyPeek")
