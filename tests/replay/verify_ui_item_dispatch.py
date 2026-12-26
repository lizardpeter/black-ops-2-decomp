"""Replay item input dispatch with typed capture storage and the choice handlers."""
import ctypes as C
import sys
from pathlib import Path

import replay
from verify_ui_choice_input import HASHES, HOOKS

RVAS = {"t6mp_msstore": 0x425290, "t6zm_msstore": 0x4265B0, "t6sp_msstore": 0x3B6CF0}
FUNCTIONS = [(b, f"{0x140000000 + rva:X}", "Item_HandleKey") for b, rva in RVAS.items()]
# scrollInfo, itemCapture, captureData, captureFunc, auto repeat, list thumb and slider thumb.
LAYOUT = {
    "t6mp_msstore": (0x41157A0, 0x41157C8, 0x41157D0, 0x41157E0, 0x424AF0, 0x424B60, 0x424F90),
    "t6zm_msstore": (0x4113820, 0x4113848, 0x4113850, 0x4113860, 0x425E10, 0x425E80, 0x4262B0),
    "t6sp_msstore": (0x3EC75B8, 0x3EC75E0, 0x3EC75E8, 0x3EC75F0, 0x3B6550, 0x3B65C0, 0x3B6A30),
}
# List hit test, slider thumb, list key, slider key, bind key and owner draw key.
DISPATCH = {
    "t6mp_msstore": (0x4217A0, 0x4215D0, 0x4226F0, 0x424FA0, 0x42AFF0, 0x402CE0),
    "t6zm_msstore": (0x422AC0, 0x4228F0, 0x423A10, 0x4262C0, 0x42C310, 0x403810),
    "t6sp_msstore": (0x3B3370, 0x3B31A0, 0x3B4230, 0x3B6A40, 0x3BEC20, 0x39BDB0),
}


def main(exe):
    build = Path(exe).stem
    defines = ["T6_STORE", "_atoi64=atoll", "_vsnprintf=vsnprintf"]
    if build != "t6mp_msstore":
        defines.append("T6_STORE_" + build[2:4].upper())
    with replay.tempdir() as tmp, replay.map_image(exe, HASHES[build]) as mem:
        sources = ["ui/ui_item_dispatch_store.cpp", "ui/ui_choice_input_store.cpp", "qcommon/com_clients.cpp",
                   "universal/dvar.cpp", "universal/q_shared.cpp"]
        lib = replay.build("ui_item_dispatch_probe.cpp", tmp, sources, defines, fakes=["va"])
        lib.ChoiceHook.restype = lib.DispatchHook.restype = C.c_void_p
        lib.CheckDispatch.argtypes = [C.c_void_p, C.POINTER(C.c_uint), C.c_uint, C.c_uint]
        layout = (C.c_uint * 7)(*LAYOUT[build])
        states, *hooks = HOOKS[build]
        mem[states:states + 24] = bytes(24)
        if build == "t6sp_msstore":
            hooks[10] = 0x738D10  # Item_YesNo_HandleKey was inlined here.
        for i, hook in enumerate(hooks):
            if hook:
                (replay.set_pointer if i >= 10 else replay.hook)(mem, hook, lib.ChoiceHook(i))
        for i, hook in enumerate(DISPATCH[build]):
            replay.hook(mem, hook, lib.DispatchHook(i))
        for seed in range(32768):
            diff = lib.CheckDispatch(mem.addr, layout, RVAS[build], seed)
            assert not diff, (seed, diff)
        print("Item_HandleKey 32768 inputs identical", flush=True)


if __name__ == "__main__":
    main(sys.argv[1])
