"""Store menu tokenization and preprocessing. Compare token bytes, script position, errors and frees."""
import ctypes as C
import sys

import replay

NAMES = ("PC_FindHashedDefine", "PC_FreeDefine", "UnreadSignToken", "PS_ReadToken", "PC_ReadToken", "PC_ReadLineHandle")
# After the functions, numtokens and sourceFiles.
RVAS = {
    "t6mp_msstore": (0xB4E70, 0xB4F10, 0xB7D10, 0xB94C0, 0xB8170, 0xB86F0, 0xD5B540, 0xD5B550),
    "t6zm_msstore": (0xB5630, 0xB56D0, 0xB84D0, 0xB9C80, 0xB8930, 0xB8EB0, 0xD595C0, 0xD595D0),
}
FUNCTIONS = [(build, f"{0x140000000 + va:X}", name) for build, rvas in RVAS.items() for name, va in zip(NAMES, rvas)]
TEXT = (b"", b"  // comment\nword", b"\n\nFOO", b"FOO alpha", b" 64", b'.5', b'"first" "second" 4', b"'a'",
        b"_name_1", b"0xff", b"==", b"=", b";", b"\\\nhello", b"\\\n\nworld", b"#if 123", b"#missing", b"#",
        b"$evalint 4", b"$bad", b"$\nfoo", b'#"wide"', b'"abc" 7', b"/* text */ 21", b"?", b"42.125",
        b"x" * 1023, b"x" * 1024, b"x" * 1025, b'"' + b'f' * 700 + b'" "' + b'g' * 330 + b'"')


def main(exe):
    build = exe.stem
    rvas = (C.c_uint * 8)(*RVAS[build])
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("precomp_probe.cpp", tmp, ["botlib/l_precomp_store.cpp", "botlib/l_script_store.cpp"],
                           defines=("T6_STORE", "_vsnprintf=vsnprintf", "malloc=BotMalloc", "free=BotFree"),
                           fakes=("PC_CopyToken", "SourceError"))
        lib.PrecompHook.restype = C.c_void_p
        lib.PrecompRun.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint, C.c_uint, C.c_char_p]
        zm = build == "t6zm_msstore"
        for i, slot in enumerate((0x8A7ED0, 0x8A79E0, 0x8A8288, 0x8A8278)):
            replay.set_pointer(mem, slot - (0x2000 if zm else 0), lib.PrecompHook(i))
        for i, target in enumerate((0xB4800, 0xB48F0, 0xB4FB0), 4):
            replay.hook(mem, target + (0x7C0 if zm else 0), lib.PrecompHook(i))
        for table in (0x8E31C0, 0xA4BA00):
            replay.set_pointer(mem, table + 8 - (0x2000 if zm else 0), lib.PrecompHook(7))
        for op, name in enumerate(NAMES):
            for seed in range(4096):
                text = TEXT[seed % len(TEXT)]
                diff = lib.PrecompRun(replay.base_of(mem), rvas, op, seed, text)
                assert not diff, (name, seed, text[:32], diff)
            print(f"{build} {name}: 4096 cases passed", flush=True)


if __name__ == "__main__":
    from pathlib import Path
    main(Path(sys.argv[1]))
