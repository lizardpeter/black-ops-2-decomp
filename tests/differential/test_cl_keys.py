"""client/cl_keys.cpp (server; the Store build inlines Key_IsCatcherActive, covered by CL_CreateCmd's Store test,
and was linked without the console's input field, which the enhanced build's console uses).

The input field: Field_AdjustScroll, Field_Paste, Field_KeyDownEvent and Field_CharEvent over fields of every
state (cursor and scroll anywhere, full lines, fixed-size or UI fonts, widths that fit or don't; positive
widths only, as a width of 0 or less never returns, B0071), with the text
measured by a fake R_TextWidth whose width depends on each character (observed, so the same measurements are made in
the same order), the clipboard faked, and the key states (Ctrl, Shift, overstrike) set.
"""
import random
import struct

from harness import OBJECTS

SERVER = ["CoDMPServer_PC"]
CLIENT_UI = 0x01237050  # clientUIActives[0]: keyCatchers at +4
PLAYER_KEYS, CLS, HUD_SCALE = 0x0122E328, 0x01237598, 0x0132FF54
FIELD, SCR_PLACE, CLIPBOARD = OBJECTS + 0x1000, OBJECTS + 0x2000, OBJECTS + 0x3000
CONSOLE_FONT, UI_FONT = 0x00C0F000, 0x00C0E000
K_CTRL, K_SHIFT = 0x9F, 0xA0
F = {}


def catchers(v):
    return lambda w: w.write(CLIENT_UI + 4, struct.pack("<i", v))


def u32(mu, va):
    return struct.unpack("<I", bytes(mu.mem_read(va, 4)))[0]


def arg(mu, i):
    from unicorn import x86_const as x86
    return u32(mu, mu.reg_read(x86.UC_X86_REG_ESP) + 4 + 4 * i)


def text_width(mu):
    text, max_chars = arg(mu, 1), arg(mu, 2)
    width, n = 0, 0
    while True:
        c = mu.mem_read(text + n, 1)[0]
        if not c or (max_chars and n >= max_chars):
            break
        width += 6 + c % 7
        n += 1
    return width


def clipboard(mu):
    return CLIPBOARD if F["clip"] is not None else 0


FAKES = {"R_TextWidth": text_width, "UI_GetFontHandle": lambda mu: UI_FONT,
         "R_NormalizedTextScale": lambda mu: F["norm"], "ScrPlace_HiResGetScaleX": lambda mu: F["hires"],
         "Sys_GetClipboardData": clipboard, "Sys_FreeClipboardData": lambda mu: None}
SEEN = {"R_TextWidth": "isii", "UI_GetFontHandle": "if", "Sys_FreeClipboardData": "x"}


def field_state(r):
    text = "".join(r.choice("ab cd_E9.;/*\"x") for _ in range(r.choice([0, 1, 5, 20, 60, 120, 254, 255])))
    cursor = r.randint(0, len(text))
    return {"text": text, "cursor": cursor, "scroll": r.randint(0, cursor), "drawWidth": r.randint(0, 50),
            "width": r.choice([1, 40, 120, 300, 640, 5000]), "charHeight": r.choice([16.0, 10.5, 48.0, 0.0]),
            "fixed": r.choice([0, 1]), "norm": r.choice([0.5, 1.0, 0.3333]), "hires": r.choice([1.0, 1.5]),
            "hud": r.choice([1.0, 0.75]), "ctrl": r.choice([0, 0, 1]), "shift": r.choice([0, 1]),
            "overstrike": r.choice([0, 0, 1]), "ui": r.choice([0, 1, 1]),
            "clip": r.choice([None, "", "hello", "a\x01b", "x" * 300, "/*"])}


def setup(p):
    def run(w):
        F.clear()
        F.update(p, clip=p["clip"], norm=p["norm"], hires=p["hires"])
        w.write(FIELD, struct.pack("<iiiifi", p["cursor"], p["scroll"], p["drawWidth"], p["width"], p["charHeight"],
                                   p["fixed"]) + p["text"].encode().ljust(256, b"\0"))
        w.write(SCR_PLACE, struct.pack("<31f", *[0.5 + 0.25 * i for i in range(31)]))
        if p["clip"] is not None:
            w.write(CLIPBOARD, p["clip"].encode() + b"\0")
        w.write(HUD_SCALE, struct.pack("<f", p["hud"]))
        w.write(CLS + 0x14C, struct.pack("<i", p["ui"]))
        w.write(CLS + 0x89B0, struct.pack("<I", CONSOLE_FONT))
        w.write(PLAYER_KEYS + 0x11C, struct.pack("<i", p["overstrike"]))
        w.write(PLAYER_KEYS + 0x124 + 0x14 * K_CTRL, struct.pack("<i", p["ctrl"]))
        w.write(PLAYER_KEYS + 0x124 + 0x14 * K_SHIFT, struct.pack("<i", p["shift"]))
    return run


def inputs(n, extra, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        p = field_state(r)
        args = [0, SCR_PLACE, FIELD] + ([extra(r)] if extra else [])
        out.append({"args": args, "setup": setup(p)})
    return out


KEYS = [0x9C, 0x9D, 0xA1, 0xA2, 0xA5, 0xA6, 0xC0, ord("a"), ord("A"), ord("e"), ord("E"), ord("z"), 13, 0x9E]
CHARS = list(range(0, 8)) + [22, 3, 8, 1, 5, 31, 32, 33, ord("*"), ord("/"), ord("a"), 126, 127, 128, 200, -1, 0x7FFF]

CASES = [
    {"name": "Key_IsCatcherActive", "ret": "bool", "builds": SERVER,
     "inputs": [{"args": [lc, mask], "setup": catchers(kc)}
                for lc in (0, -1) for mask in (1, 4, 0x10, 0x48, -1) for kc in (0, 4, 0x10, 0x40, 0x7FFFFFFF)]},
    {"name": "Field_AdjustScroll", "ret": "void", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": inputs(250, None, 550)},
    {"name": "Field_Paste", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": inputs(200, None, 627)},
    {"name": "Field_KeyDownEvent", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN, "inputs": inputs(300, lambda r: r.choice(KEYS), 661)},
    {"name": "Field_CharEvent", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": inputs(350, lambda r: r.choice(CHARS), 740)},
]
