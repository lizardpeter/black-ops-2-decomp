"""win32/ (win_main.cpp, win_syscon.cpp, win_net.cpp, win_wndproc.cpp, ...) and qcommon/threads.cpp's small functions in the
Store, with auto() (its docstring has the method).
(A decorated name is a function whose plain name is a server case in another file.)
"""
import random
import struct

import test_client_party_store as K
import test_client_store as C
import test_party_store as P
import test_qcommon_store as Q
from auto import _image
from harness import TLS_BLOCK

S, reg, one, crt, pointed, A = P.S, C.reg, K.one, Q.crt, Q.pointed, Q.A
some = lambda *values: lambda mu: S["rnd"].choice(values)
USER = "user32.dll!"
P.IMPORTS.update({
    USER + "ShowWindow": (crt("ShowWindow", "ii", lambda m, *a: 1), 0),
    USER + "SendMessageA": (crt("SendMessageA", "iiii", lambda m, *a: 0), 0),
    USER + "ShowCursor": (crt("ShowCursor", "i", lambda m, *a: 0), 0),
    USER + "DestroyWindow": (crt("DestroyWindow", "i", lambda m, *a: 1), 0),
    USER + "GetActiveWindow": (crt("GetActiveWindow", "", lambda m, *a: 0x77), 0),
    USER + "MessageBoxA": (crt("MessageBoxA", "issi", lambda m, *a: 1), 0),
    USER + "MapVirtualKeyA": (crt("MapVirtualKeyA", "ii", lambda m, *a: S["rnd"].choice((0x41, 0xB5, 0xE4, 0xFC, 0xAA, 0x7F, 0x80, 0x1E0))), 0),
    "kernel32.dll!GetModuleHandleA": (crt("GetModuleHandleA", "i", lambda m, *a: 0x140000000), 0),
    "kernel32.dll!WaitForSingleObject": (crt("WaitForSingleObject", "ii", lambda m, *a: S["waits"].pop(0) if S["waits"] else 0), 0),
    "api-ms-win-crt-heap-l1-1-0.dll!free": (crt("free", "i", lambda m, *a: 0), 0),
})


def console(w, rnd):
    w.write(0x144211050, struct.pack("<5Q", rnd.choice((0, 5)), 6, 7, 8, 9) + b"\x5a" * 512)


def events(w, rnd):
    tail = rnd.choice((0, 7, 1000, -5))
    w.write(0x1421E4480, struct.pack("<ii", tail + rnd.choice((0, 3, 255, 256, 257)), tail))
    for i in range(256):
        w.u64(0x1421E2480 + 0x20 * i + 0x18, 0 if (i + tail) % 2 else 0x1234)


def addresses(w, rnd):
    ip = rnd.choice(((10, 1, 2, 3), (127, 0, 0, 1), (169, 254, 1, 1), (169, 253, 1, 1), (172, 16, 0, 1), (172, 31, 9, 9), (172, 32, 0, 1),
                     (192, 168, 1, 1), (192, 169, 1, 1), (80, 90, 100, 1), (80, 90, 101, 1), (80, 91, 100, 1), (81, 90, 100, 1)))
    w.write(P.ADDRESS, bytes(ip) + struct.pack("<HxxiiHxx", 3074, rnd.choice((4, 4, 4, 4, 4, 0, 1, 2)), 0, 0))
    count = rnd.randrange(3)
    w.u32(0x14420E66C, count)
    w.write(0x144210FF0, bytes((1, 2, 3, 4)) * (count - 1) + bytes((80, 90, 100, 7)) if count else bytes(4))


def keyboard(w, rnd):
    w.u32(C.UI + 4, rnd.choice((0, 0, 1, 8, 0x10, 0x20)))
    for at, size in ((0x140905F80, 0x124), (0x140905F50, 48)):  # the tables as the exe has them
        w.write(at, _image(K.BUILD).mapped[at - 0x140000000:at - 0x140000000 + size])


def threads(w, rnd):
    Q.any_thread(w, rnd)
    w.u8(0x1421E2465, rnd.choice((0, 1, 1)))
    w.write(0x14420FE10, rnd.choice((b"", b"the disk is full")).ljust(32, b"\0"))


def pressed(name):
    case = one(name, "00", more=keyboard, seeds=1500)
    for i, given in enumerate(case["inputs"]):
        rnd = random.Random(f"{name} {i}")
        given["args"] = [("q", rnd.choice((0x29, 0x1E, 0x1E, 0x52)) << 16 | rnd.randrange(2) << 24 | 1),
                         ("q", rnd.choice((0, 0x91, 0x92, 0x60, 0x69, 0x6A, 0x6E, 0x41, 0xDE, rnd.randrange(256))))]
    return case


def waiting(w, rnd):
    S["waits"] = rnd.choice(([0], [258, 0], [258, 258, 258, 0]))
    w.u64(0x14283CB70, rnd.choice((0, A)))
    w.u64(A + 0x10, 0x140460790)  # the video player's function: any that is replaced and logged


def tables(w, rnd):
    w.write(TLS_BLOCK + 0xB0, struct.pack("<Q", A))
    w.write(A, bytes(40))


def tokens(mu):
    """Com_ParseExt: the texts, each followed by its translation, up to an empty one."""
    m, rnd = S["w"].m, S["rnd"]
    at, = struct.unpack("<Q", mu.mem_read(reg(mu, "RCX"), 8))
    m.observed.append(("from", at))
    if S["tokens"]:
        text = S["tokens"].pop(0)
    else:
        text = b""
    m.program_write(reg(mu, "RCX"), struct.pack("<Q", at + 5))
    return S["w"].cstr(text.decode()) if text else S["empty"]


def translations(w, rnd):
    Q.sessions(w, rnd)
    w.u64(0x14420E678, rnd.choice((0, 1, 1, 1, 1)) * w.cstr("texts"))
    S["empty"] = w.cstr("")
    S["tokens"] = rnd.choice(([], [b"A", b"b"], [b"WIN_ERROR", b"Fehler"], [b"A", b"x", b"WIN_ERROR", b"Fehler"], [b"A", b"x", b"WIN_ERROR"],
                              [b"WIN_ERRORS", b"x", b"WIN_ERRO", b"y", b"C", b"z"]))


CASES = [
    one("Sys_ShowConsole", more=console, seeds=20),
    one("Sys_SetErrorText", "s", more=console, strings=(b"out of memory", b"x" * 600, None), seeds=60, fakes={
        "Win_LocalizeRef": lambda mu: S["w"].cstr("Error")}),
    pointed("Sys_QueueEvent", "TkkkkP", {"P": A}, more=events, seeds=300),
    pointed("Sys_CopyCpuidString", "Dsz", {"D": A}, strings=(b"  GenuineIntel", b"Intel(R) Core", b"", b"        ", b"a")),
    one("Sys_QuitAndStartProcess", "ss", strings=(b"zm.exe", b"+zm", None), fakes={"Com_sprintf": C.path_format},
        calls={"Com_sprintf": "i:qisss"}, seeds=40),
    one("Sys_IsLANAddress", "a", more=addresses, seeds=1000, fakes={"Com_IsDedicatedServer": some(0, 0, 0, 0, 0, 0, 0, 1)}),
    pressed("MapKey"),
    one("Win_LocalizeRef", "s", strings=(b"WIN_ERROR",), more=translations, seeds=300, fakes={
        "Com_GetParseThreadInfo": Q.my_session, "Com_ParseExt": tokens, "Com_Error": P.no_return}, calls={"Com_ParseExt": "q:xi"}),
    one("Sys_RequestQuit", more=threads),
    one("Sys_CheckQuitRequest", more=threads),
    one("Sys_SyncDatabase", more=waiting, seeds=30, fakes={"Com_IsAddonMap": lambda mu: 0}, observe={"Com_IsAddonMap": ""}),
    one("?Sys_IsMainThread@@YA_NXZ", more=threads),
    one("?Sys_IsServerThread@@YA_NXZ", more=threads),
    one("?Com_InitThreadData@@YAXH@Z", "n", more=tables, seeds=60),
]
