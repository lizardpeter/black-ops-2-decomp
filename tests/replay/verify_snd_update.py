"""Sound worker replay with real command queue reads and mocked mixer, handlers and timer."""
import ctypes as ct

import replay

# Worker, timer IAT (absent in Campaign), process, update, free, then the probe's WorkerState.
BUILDS = {
    "t6mp_msstore": (0x56DCC0, 0x8A7208, 0x56E250, 0x55D430, 0x78CC00, 0x24E6DB8, 0x24E6DA8, 0x24E6DB0,
                     0x24E8DC0, 0x24BCB8C, 0x24F0348, 0x24F0324, 0x24A3584, 0x4264A04, 0x21E1B50),
    "t6zm_msstore": (0x56F020, 0x8A5208, 0x56F5B0, 0x55E790, 0x78A740, 0x24E4E38, 0x24E4E28, 0x24E4E30,
                     0x24E6E40, 0x24BAC0C, 0x24EE3C8, 0x24EE3A4, 0x24A1604, 0x4262A84, 0x21DFBD0),
    "t6sp_msstore": (0x4F7D50, 0, 0x4F8210, 0x4E7720, 0x632060, 0x21554B8, 0x21554A8, 0x21554B0,
                     0x21574C0, 0x212B28C, 0x215EA48, 0x215EA24, 0x2111C84, 0x402F5DC, 0x1D539A8),
}
FUNCTIONS = [(b, f"{0x140000000 + row[0]:X}", "updatesound_workerCallback") for b, row in BUILDS.items()]
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}


def main(exe, build=None):
    build = build or exe.stem
    entry, timer, process, update, free, *fields = BUILDS[build]
    defines = ["T6_STORE", "__declspec(x)=", "__int64=long long"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("snd_update_probe.cpp", tmp, ["sound/snd_update_store.cpp", "sound/snd_public_async_store.cpp"],
                           defines=defines)
        if timer:
            replay.set_pointer(mem, timer, ct.cast(lib.timer_hook, ct.c_void_p).value)
        for rva, hook in ((process, lib.process_hook), (update, lib.update_hook), (free, lib.free_hook)):
            replay.hook(mem, rva, ct.cast(hook, ct.c_void_p).value)
        state = (ct.c_void_p * len(fields))(*(mem.addr + f for f in fields))
        for flags in range(16):
            for tail in (0, 997, 1020, 1023):
                for n in (0, 1, 7, 8, 9, 15, 16, 31, 32, 33):
                    if lib.compare_worker(state, ct.c_void_p(mem.addr + entry), n, tail, flags):
                        raise AssertionError(f"{build}: {flags=} {n=} {tail=}")
