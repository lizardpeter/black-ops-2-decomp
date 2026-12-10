"""client/cl_keys.cpp (server; the Store build inlines Key_IsCatcherActive, covered by CL_CreateCmd's Store test,
and was linked without the console's input field, which the enhanced build's console uses).

The input field: Field_AdjustScroll, Field_Paste, Field_KeyDownEvent and Field_CharEvent over fields of every
state (cursor and scroll anywhere, full lines, fixed-size or UI fonts, widths that fit or don't; positive
widths only, as a width of 0 or less never returns, B0071), with the text
measured by a fake R_TextWidth whose width depends on each character (observed, so the same measurements are made in
the same order), the clipboard faked, and the key states (Ctrl, Shift, overstrike) set.

The console's keys: Console_IsScrollUpKey/DownKey over every key with Shift and Ctrl; Console_Key over every key it
handles with the history in any state (empty, full, wrapped, walked back), the line starting with / or \\, rcon,
quit, kill or empty, connected or not, a completion shown or not, Tab pressed once or twice, with the console's
own functions (paging, completion, the command buffer) observed; CL_CharEvent and CL_ConsoleCharEvent for each
catcher.
"""
import random
import struct

from harness import OBJECTS, SCRATCH

SERVER = ["CoDMPServer_PC"]
CLIENT_UI = 0x01237050  # clientUIActives[0]: keyCatchers at +4
PLAYER_KEYS, CLS, HUD_SCALE = 0x0122E328, 0x01237598, 0x0132FF54
FIELD, SCR_PLACE, CLIPBOARD = OBJECTS + 0x1000, OBJECTS + 0x2000, OBJECTS + 0x3000
CONSOLE_FONT, UI_FONT = 0x00C0F000, 0x00C0E000
VA_INFO = SCRATCH + 0x80000  # what Sys_GetValue(1) returns: this thread's va_info_t, for va
K_CTRL, K_SHIFT, K_ALT = 0x9F, 0xA0, 0x9E
CONSOLE_FIELD, HISTORY, HISTORY_LINE, NEXT_HISTORY = 0x0122E208, 0x0122FC50, 0x0122DDF0, 0x0122E200
SHOULD_COMPLETE, FIELD_WIDTH, CHAR_HEIGHT = 0x0122DDFC, 0x00D97038, 0x00D9703C
SCR_PLACE_FULL = 0x0132FF58  # the console's field is placed in scrPlaceFull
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
         "Sys_GetClipboardData": clipboard, "Sys_FreeClipboardData": lambda mu: None,
         "Sys_GetValue": lambda mu: VA_INFO}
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


def field_bytes(text, cursor=None):
    cursor = len(text) if cursor is None else cursor
    return struct.pack("<iiiifi", cursor, 0, 0, 300, 16.0, 1) + text.encode().ljust(256, b"\0")


def pix_end(m, mu):
    m.observed.append(("D3DPERF_EndEvent",))
    mu.reg_write(__import__("unicorn").x86_const.UC_X86_REG_EAX, 0)


CONSOLE_FAKES = dict(FAKES, **{
    "Con_CommitToAutoComplete": lambda mu: F["commit"], "Con_CancelAutoComplete": lambda mu: F["cancel"],
    "Con_CycleAutoComplete": lambda mu: F["cycle"], "CL_AllLocalClientsDisconnected": lambda mu: F["disc"],
    "Con_AllowAutoCompleteCycling": lambda mu: None, "Con_PageUp": lambda mu: None, "Con_PageDown": lambda mu: None,
    "Con_Top": lambda mu: None, "Con_Bottom": lambda mu: None, "CompleteCommand": lambda mu: None,
    "SCR_UpdateScreen": lambda mu: None, "Cbuf_AddText": lambda mu: None, "Com_Printf": lambda mu: None,
    "DevGui_IsActive": lambda mu: F["devgui"], "UI_KeyEvent": lambda mu: None,
    "PIXBeginNamedEvent": lambda mu: None, "Sys_IsRenderThread": lambda mu: F["render"],
    "ScrPlace_GetView": lambda mu: SCR_PLACE})
CONSOLE_SEEN = dict(SEEN, **{
    "Con_CommitToAutoComplete": "", "Con_CancelAutoComplete": "", "Con_CycleAutoComplete": "i",
    "Con_AllowAutoCompleteCycling": "b", "Con_PageUp": "", "Con_PageDown": "", "Con_Top": "", "Con_Bottom": "",
    "CompleteCommand": "i", "SCR_UpdateScreen": "", "Cbuf_AddText": "is", "Com_Printf": "iss",
    "UI_KeyEvent": "iii", "PIXBeginNamedEvent": "is", "CL_AllLocalClientsDisconnected": ""})
CONSOLE_IMPORTS = {"d3d9.dll!D3DPERF_EndEvent": (pix_end, 0)}
LINES = ["", "map_restart", "/map mp_raid", "\\quit", "quit", "kill", "killserver", "rcon status", "rconx",
         "say hi", "x" * 255]


def console_setup(p):
    def run(w):
        F.clear()
        F.update(p, norm=1.0, hires=1.0)
        w.write(CONSOLE_FIELD, field_bytes(p["line"], p["cursor"]))
        if p["clip"] is not None:
            w.write(CLIPBOARD, p["clip"].encode() + b"\0")
        for i in range(32):
            w.write(HISTORY + 0x118 * i, field_bytes(f"hist{i}" if i < p["filled"] else ""))
        w.write(HISTORY_LINE, struct.pack("<i", p["hline"]))
        w.write(NEXT_HISTORY, struct.pack("<i", p["next"]))
        w.write(SHOULD_COMPLETE, bytes([p["should"]]))
        w.write(FIELD_WIDTH, struct.pack("<i", 612))
        w.write(CHAR_HEIGHT, struct.pack("<f", 12.0))
        for place in (SCR_PLACE, SCR_PLACE_FULL):
            w.write(place, struct.pack("<31f", *[0.5 + 0.25 * i for i in range(31)]))
        w.write(HUD_SCALE, struct.pack("<f", 1.0))
        w.write(CLS + 0x14C, struct.pack("<i", 1))
        w.write(CLS + 0x89B0, struct.pack("<I", CONSOLE_FONT))
        w.write(PLAYER_KEYS + 0x11C, struct.pack("<i", 0))
        for k, v in ((K_CTRL, p["ctrl"]), (K_SHIFT, p["shift"]), (K_ALT, p["alt"])):
            w.write(PLAYER_KEYS + 0x124 + 0x14 * k, struct.pack("<i", v))
        w.write(CLIENT_UI + 4, struct.pack("<i", p["catchers"]))
        w.write(CLIENT_UI + 8, struct.pack("<i", p["conn"]))
        w.write(PLAYER_KEYS, field_bytes(p["line"][:40]))
    return run


def console_state(r):
    # not negative: a count past 2^31 commands takes its slot by signed modulo, before the array (the original's
    # three branches for that aren't reached)
    nxt = r.choice([0, 1, 5, 31, 32, 33, 70])
    line = r.choice(LINES)
    return {"line": line, "cursor": r.randint(0, len(line)), "filled": min(max(nxt, 0), 32), "next": nxt,
            "hline": r.choice([nxt, max(nxt - 1, 0), max(nxt - 31, 0), max(nxt - 32, 0), 0]),
            "should": r.choice([0, 1]), "ctrl": r.choice([0, 0, 1]), "shift": r.choice([0, 0, 1]),
            "alt": r.choice([0, 0, 1]), "commit": r.choice([0, 0, 1]), "cancel": r.choice([0, 1]),
            "cycle": r.choice([0, 1]), "disc": r.choice([0, 1]), "devgui": r.choice([0, 0, 0, 1]),
            "render": r.choice([0, 1]), "catchers": r.choice([0, 1, 8, 0x20, 0x21, 0x28, 0x10]),
            "conn": r.choice([0, 0, 1, 9]), "clip": r.choice([None, "abc"])}


CONSOLE_KEYS = [9, 13, 0xBF, 27, 127, ord("l"), ord("L"), ord("p"), ord("n"), ord("a"), ord("e"), ord("x"), 0x9A,
                0x9B, 0x9C, 0x9D, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xB7, 0xB9, 0xBB, 0xBD, 0xC0, 0xCD, 0xCE]
TYPED = [8, 22, 3, 1, 5, ord("`"), ord("~"), ord("a"), ord("/"), ord("*"), 32, 127, 200]


def console_inputs(n, keys, seed, lc_first=True):
    r = random.Random(seed)
    return [{"args": [0, r.choice(keys)], "setup": console_setup(console_state(r))} for _ in range(n)]


def paste_inputs():
    """Shift+Insert with clipboard text: the paste is reported, so the completions may cycle again."""
    r = random.Random(1197)
    out = []
    for key in (0xA1, 0xC0):
        for line in ("", "map", "x" * 250):
            p = dict(console_state(r), line=line, cursor=len(line), shift=1, ctrl=0, alt=0, clip="abc", commit=0)
            out.append({"args": [0, key], "setup": console_setup(p)})
    return out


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
 
    {"name": "Console_IsScrollUpKey", "ret": "bool", "builds": SERVER,
     "inputs": [{"args": [k, sh, c]} for k in CONSOLE_KEYS + [ord("P"), ord("N")] for sh in (0, 1) for c in (0, 5)]},
    {"name": "Console_IsScrollDownKey", "ret": "bool", "builds": SERVER,
     "inputs": [{"args": [k, sh, c]} for k in CONSOLE_KEYS + [ord("P"), ord("N")] for sh in (0, 1) for c in (0, 5)]},
    {"name": "Console_Key", "ret": "void", "builds": SERVER, "fakes": CONSOLE_FAKES, "observe": CONSOLE_SEEN,
     "imports": CONSOLE_IMPORTS, "inputs": console_inputs(500, CONSOLE_KEYS, 1196) + paste_inputs()},
    {"name": "CL_ConsoleCharEvent", "ret": "void", "builds": SERVER, "fakes": CONSOLE_FAKES,
     "observe": CONSOLE_SEEN, "imports": CONSOLE_IMPORTS, "inputs": console_inputs(150, TYPED, 3584)},
    {"name": "CL_CharEvent", "ret": "void", "builds": SERVER, "fakes": CONSOLE_FAKES, "observe": CONSOLE_SEEN,
     "imports": CONSOLE_IMPORTS, "inputs": console_inputs(300, TYPED, 3592)},
]
