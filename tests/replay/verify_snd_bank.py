"""Native Store checks for sound bank helpers, including the frame-rate jump table."""
import ctypes as ct

import replay

RATES = {"t6mp_msstore": 0x561610, "t6zm_msstore": 0x562970, "t6sp_msstore": 0x4EB8F0}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", "SND_AssetBankGetFrameRate") for b, rva in RATES.items()]
HASHES = {**replay.STORE_SHA256, "t6sp_msstore": "0404f79cb36394b14cfc3321b7aa126a08518531564fa042fc14b82debe45c89"}


def main(exe, build=None):
    build = build or exe.stem
    defines = ["T6_STORE", "__declspec(x)=", "__int64=long long"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        lib = replay.build("snd_bank_probe.cpp", tmp, ["sound/snd_bank_store.cpp"], defines=defines)
        result = lib.rates(ct.c_void_p(mem.addr + RATES[build]))
        if result:
            raise AssertionError(f"{build}: frameRateIndex={result - 1}")
