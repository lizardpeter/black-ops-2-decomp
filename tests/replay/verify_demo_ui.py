"""Replay every segment query against each Store theater implementation."""
import ctypes as C

import replay

FUNCTIONS = [(b, va, "Demo_GetSegmentInformation")
             for b, va in [("t6mp_msstore", "1405F7530"), ("t6zm_msstore", "1405F7430")]]
# demo and the calls to va, sprintf, UI_SecondsAsTimeDisplay, UI_SafeTranslateString, and the stars helper.
ADDRESSES = {
    "t6mp_msstore": (0x1425A3280, 0x472000, 0x0B0350, 0x404360, 0x3FF450, 0x21C410),
    "t6zm_msstore": (0x1425A1300, 0x472CF0, 0x0B02A0, 0x404E90, 0x3FFFF0, 0x21DE70),
}


def main(exe):
    build = exe.stem
    fn = next(int(va, 16) for b, va, _ in FUNCTIONS if b == build)
    demo, *hooks = ADDRESSES[build]
    with replay.tempdir() as tmp, replay.map_image(exe, replay.STORE_SHA256[build]) as mem:
        lib = replay.build("demo_ui_probe.cpp", tmp, ["demo/demo_ui.cpp"],
                           defines=("T6_STORE", "_WIN64"))
        for addr, hook in zip(hooks, [lib.Format, lib.ClockFormat, lib.Seconds, lib.Translate, lib.Stars]):
            replay.hook(mem, addr, C.cast(hook, C.c_void_p).value)
        lib.Query.argtypes = [C.c_void_p, C.c_void_p, C.c_int, C.c_int, C.c_char_p, C.c_int]
        lib.Query.restype = C.c_char_p
        keys = [None, b"", b"unknown", b"NaMe", b"duration", b"durationTimeDisplay", b"durationLocString",
                b"transition", b"transitionVALUE", b"totalClipDurationTimeDisplay", b"totalclipduration",
                b"score", b"stars"]
        for count in (-1, 0, 1, 2, 3, 19, 20):
            for index in sorted({0, 1, max(0, count - 1), 19}):
                for duration in (-61001, 0, 999, 60000, 3600999, 2147483647):
                    for key in keys:
                        args = count, index, key, duration
                        expected = lib.Query(demo, fn, *args)
                        actual = lib.Query(None, None, *args)
                        assert actual == expected, (args, expected, actual)
