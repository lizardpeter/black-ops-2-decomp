"""Replay the server-command filter, recipient masks, circular command queues and snapshot header."""
import ctypes as C
import pathlib
import random
import struct
import sys

import replay

# Demo_WriteServerCommands, Demo_WriteSnapshotStartData, demo, svs, Com_Parse, I_stricmp, MSG_WriteString, LongNoSwap.
ADDRESSES = {
    "t6mp_msstore": (0x5F1AE0, 0x5F2050, 0x25A3280, 0x2FFD580, 0x4718C0, 0x471C80, 0x3ACDC0, 0x471A80),
    "t6zm_msstore": (0x5F19E0, 0x5F1F50, 0x25A1300, 0x2FFB600, 0x4725B0, 0x472970, 0x3AD100, 0x472770),
}
# __chkstk, Com_GetParseThreadInfo, memcpy, memset, atoi, strchr, BigLong.
SUPPORT = {
    "t6mp_msstore": (0x8706C0, 0x470E90, 0x8A7A60, 0x8A79E0, 0x8A7DC0, 0x8A79C8, 0x41C4FA0),
    "t6zm_msstore": (0x86E1B0, 0x471B80, 0x8A5A60, 0x8A59E0, 0x8A5DC0, 0x8A59C8, 0x41C3020),
}
FUNCTIONS = [(build, f"{0x140000000 + rvas[i]:X}", name) for build, rvas in ADDRESSES.items()
             for i, name in enumerate(("Demo_WriteServerCommands", "Demo_WriteSnapshotStartData"))]


def cases():
    # Repeated commands in the first active client's list stay separate. Later clients' commands are merged.
    yield 0, 8192, [(5, 0, 0, 127, [b"V A", b"V A"]), (5, 0, 0, 13, [b"V a", b"V A"])]
    for flags in range(8):
        for size in range(25):
            yield flags, size, []
            yield flags, size, [(3, 0, 0, 1, [b"V inactive"]), (5, 0, 0, 1, [b"V text"])]
    keys = (12, 14, 0x143, 0x154, 0x156, 0x167, 0x424, 0x425, 0x436, 0x635, 0x6FA, 0x7F9, 0xA41, 0xA80)
    commands = [f'2 {key + delta} "value"'.encode() for key in keys for delta in (-1, 0, 1)]
    commands += [f"{letter} first".encode() for letter in "#@MN_efmnVvghijk$"]
    for session in range(4):
        for pm in (0, 9, 10, 11):
            yield 3, 8192, [(5, session, pm, 111, commands)]
    rng = random.Random(0x5F1AE0)
    for _ in range(150):
        inputs = []
        for i in range(rng.randrange(1, 19)):
            inputs.append((rng.choice((3, 5, 5)), rng.randrange(4), rng.choice((0, 10)), rng.randrange(1, 260),
                           rng.choices(commands, k=rng.randrange(15))))
        yield rng.randrange(8), 8192, inputs


def main(exe):
    build = pathlib.Path(exe).stem
    rvas = (C.c_uint * 8)(*ADDRESSES[build])
    stack, parser, copy, fill, atoi, find, big_long = SUPPORT[build]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_record_commands_probe.cpp", tmp, ["demo/demo_record_commands.cpp"],
                           defines=("T6_STORE", "_WIN64", "__int64=long long", "__cdecl="))
        mem[stack] = 0xC3  # Windows TEB stack probe
        replay.hook(mem, parser, C.cast(lib.CommandParser, C.c_void_p).value)
        replay.set_pointer(mem, big_long, mem.addr + rvas[7])
        for slot, hook in ((copy, lib.CommandCopy), (fill, lib.CommandFill), (atoi, lib.CommandAtoi), (find, lib.CommandFind)):
            replay.set_pointer(mem, slot, C.cast(hook, C.c_void_p).value)
        lib.CommandRun.argtypes = [C.c_void_p, C.c_void_p, C.c_bool] + [C.c_int] * 3 + [C.c_void_p] * 3
        lib.CommandRun.restype = None
        a, b = (C.create_string_buffer(lib.CommandSize()) for _ in range(2))
        for i, (flags, size, inputs) in enumerate(cases()):
            fields = [v for *info, cmds in inputs for v in (*info, len(cmds))]
            commands = [cmd for *_, cmds in inputs for cmd in cmds]
            args = flags, size, len(inputs), (C.c_int * len(fields))(*fields), (C.c_char_p * len(commands))(*commands)
            lib.CommandRun(mem.addr, rvas, True, *args, a)
            lib.CommandRun(mem.addr, rvas, False, *args, b)
            assert a.raw == b.raw, (i, flags, size, next(j for j, (x, y) in enumerate(zip(a.raw, b.raw)) if x != y))
            if not i:
                assert a.raw[:18] == struct.pack("<BI4sBI4s", 10, 3, b"V A", 10, 1, b"V A")  # B0806
            if not inputs and flags == 1 and size >= 20:
                assert a.raw[:20] == struct.pack("<BIIBIIBB", 3, 173, 0, 12, 11000, 10996, 13, 0xA0)


if __name__ == "__main__":
    main(sys.argv[1])
