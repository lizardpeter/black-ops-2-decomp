"""Compare slider input callbacks and exact thumb positions, including high-resolution scaling."""
import ctypes as C
import sys
from pathlib import Path

import replay
from verify_ui_choice_input import HASHES, HOOKS
from verify_ui_mouse import LAYOUT

NAMES = ("Item_Slider_ThumbPosition", "Scroll_Slider_SetThumbPos", "Scroll_Slider_ThumbFunc", "Item_Slider_HandleKey")
RVAS = {
    "t6mp_msstore": (0x4215D0, 0x424D20, 0x424F90, 0x424FA0),
    "t6zm_msstore": (0x4228F0, 0x426040, 0x4262B0, 0x4262C0),
    "t6sp_msstore": (0x3B31A0, 0x3B67F0, 0x3B6A30, 0x3B6A40),
}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", n) for b, row in RVAS.items()
             for n, rva in zip(NAMES, row, strict=True)]


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE"] + ([] if build == "t6mp_msstore" else ["T6_STORE_" + build[2:4].upper()])
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        sources = ["ui/ui_slider_store.cpp", "qcommon/com_clients.cpp", "universal/dvar.cpp", "client/screen_placement.cpp"]
        lib = replay.build("ui_slider_probe.cpp", tmp, sources, defines)
        lib.ChoiceHook.restype = C.c_void_p
        lib.CheckSlider.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint, C.c_uint, C.c_uint]
        states, *hooks = HOOKS[build]
        layout = (C.c_uint * 4)(*LAYOUT[build], states)
        for i, hook in enumerate(hooks):
            if hook:
                (replay.set_pointer if i >= 10 else replay.hook)(mem, hook, lib.ChoiceHook(i))
        for op, rva in enumerate(RVAS[build]):
            for seed in range(8192):
                diff = lib.CheckSlider(mem.addr, layout, rva, op, seed)
                assert not diff, (NAMES[op], seed, diff)
            print(NAMES[op], "8192 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
