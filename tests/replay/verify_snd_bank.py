"""Native checks for Store sound bank lookups, load queues, callbacks, and TOC checks."""
import ctypes as ct

import replay

NAMES = ("SND_AssetBankGetFrameRate", "SND_EntryCompare", "SND_CompareAssetLoads", "SND_FindNextAssetToLoad",
         "SND_LoadAssetCallback", "SND_BankReadCallback", "SND_TocCheck")
# Function RVAs in NAMES order, then g_sb and the qsort import slot.
BUILDS = {
    "t6mp_msstore": (0x561610, 0x561600, 0x561690, 0x5616C0, 0x561710, 0x562EF0, 0x5635E0, 0x250C780, 0x8A8320),
    "t6zm_msstore": (0x562970, 0x562960, 0x5629F0, 0x562A20, 0x562A70, 0x564250, 0x564940, 0x250A800, 0x8A6320),
    "t6sp_msstore": (0x4EB8F0, 0x4EB8E0, 0x4EB970, 0x4EB9A0, 0x4EB9F0, 0x4ED020, 0x4ED6D0, 0x2176E80, 0x739210),
}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", name) for b, row in BUILDS.items() for name, rva in zip(NAMES, row)]
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}


def main(exe, build=None):
    build = build or exe.stem
    defines = ["T6_STORE", "__declspec(x)=", "__int64=long long"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("snd_bank_probe.cpp", tmp, ["sound/snd_bank_store.cpp", "sound/snd_bank_load_store.cpp"],
                           defines=defines)
        *rvas, sort = BUILDS[build]
        replay.set_pointer(mem, sort, ct.cast(lib.sort_entries, ct.c_void_p).value)
        rates, entries, loads, next_load, asset, bank, toc, sb = (ct.c_void_p(mem.addr + rva) for rva in rvas)
        for fn, args in ((lib.rates, (rates,)), (lib.comparators, (entries, loads)), (lib.callbacks, (asset, bank)),
                         (lib.queue, (sb, next_load)), (lib.toc, (sb, toc))):
            result = fn(*args)
            if result:
                raise AssertionError(f"{build}: {fn.__name__} failed ({result})")
