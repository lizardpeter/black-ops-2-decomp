"""client/cl_console.cpp (server; the Store build keeps the message windows but has no console).

Paging over output windows of every fill (empty, under a screen, many screens) and scroll position; the completion
state's helpers (cycling, cancelling, committing a choice to the line, for dvar commands too) over choices, counts
and lines; the match tests (prefix only, contiguous, in order) and the common start of a list, over names and
queries. The line is tokenized by the original's own tokenizer.
"""
import random
import struct

from harness import OBJECTS, SCRATCH

SERVER = ["CoDMPServer_PC"]
CON, GLOB, CONSOLE_FIELD = 0x01218E50, 0x01218868, 0x0122E208
IGNORE_PREFIX_ONLY, MAX_SHOWN = 0x012186A4, 0x00D97034
CLIENT_UI = 0x01237050
STRINGS, LIST = OBJECTS + 0x1000, OBJECTS + 0x3000
WINDOW_ACTIVE, DISPLAY_OFFSET, VISIBLE = 0x4 + 0x2C, 0x1023C, 0x1024C
F = {}

def arg(mu, i):
    from unicorn import x86_const as x86
    return struct.unpack("<I", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_ESP) + 4 + 4 * i, 4)))[0]


# Sys_GetValue(n): this thread's value n (va's buffers, the tokenizer's CmdArgs, ...), each a zeroed scratch block
FAKES = {"Dvar_GetBool": lambda mu: F["prefixOnly"], "Sys_GetValue": lambda mu: SCRATCH + 0x80000 + 0x10000 * arg(mu, 0)}
SEEN = {"Dvar_GetBool": "x", "Sys_GetValue": "i"}
NAMES = ["map", "map_restart", "MAP_rotate", "mapname", "cg_fov", "cg_fovScale", "g_gametype", "sv_maprotation",
         "fast_restart", "m", ""]


def paging(r):
    p = {"active": r.choice([0, 1, 5, 30, 31, 32, 200, 1024]), "visible": r.choice([0, 1, 30, 31, 60]),
         "offset": None}
    p["offset"] = r.choice([0, 1, p["active"], p["active"] - 1, p["active"] + 3, p["visible"], -5])

    def setup(w):
        w.write(CON + WINDOW_ACTIVE, struct.pack("<i", p["active"]))
        w.write(CON + DISPLAY_OFFSET, struct.pack("<i", p["offset"]))
        w.write(CON + VISIBLE, struct.pack("<i", p["visible"]))
    return {"args": [], "setup": setup}


def field_bytes(text):
    return struct.pack("<iiiifi", len(text), 0, 0, 300, 16.0, 1) + text.encode().ljust(256, b"\0")


def glob_setup(r, extra=None):
    p = {"choice": r.choice(["", "map_restart", "cg_fov", "x" * 63]), "index": r.choice([-1, -2, 0, 1, 2, 7]),
         "count": r.choice([0, 1, 2, 3, 8, 40]), "exact": r.choice([0, 1]), "may": r.choice([0, 1]),
         "maxShown": r.choice([2, 8, 24]), "prefixOnly": r.choice([0, 1]),
         "line": r.choice(["", "map", " map", "map ", "set cg_f", "seta na", "reset", "toggle x", "togglep",
                           "SET cg", "\\map_r", "/set g", "say hi there", "x" * 250])}

    def setup(w):
        F.clear()
        F.update(p)
        w.write(GLOB, p["choice"].encode().ljust(64, b"\0") + struct.pack("<ii", p["index"], p["count"]))
        w.write(GLOB + 0x50, bytes([p["exact"], p["may"]]))
        w.write(MAX_SHOWN, struct.pack("<i", p["maxShown"]))
        w.write(CONSOLE_FIELD, field_bytes(p["line"]))
        if extra:
            extra(w, r)
    return setup


def glob_inputs(n, seed, args=lambda r: []):
    r = random.Random(seed)
    return [{"args": args(r), "setup": glob_setup(r)} for _ in range(n)]


def match_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        query = r.choice(NAMES[:-1] + ["xmapx", "mAp", "a", "m_a_p", "fov"])
        text = r.choice(["map", "MAP", "mp", "fov", "cg", "m", "ma_p", "zz"])
        p = {"prefixOnly": r.choice([0, 1]), "ignore": r.choice([0, 1])}

        def setup(w, p=p, query=query, text=text):
            F.clear()
            F.update(p)
            w.write(STRINGS, query.encode() + b"\0")
            w.write(STRINGS + 0x100, text.encode() + b"\0")
            w.write(IGNORE_PREFIX_ONLY, bytes([p["ignore"]]))
        out.append({"args": [STRINGS, STRINGS + 0x100, r.randint(1, len(text))], "setup": setup})
    return out


def list_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        names = r.sample(NAMES, r.randint(0, len(NAMES)))
        prefix = r.choice(["", "m", "MA", "map_", "cg_f", "x", "fast_restartx"])
        size = r.choice([256, 4, 1])

        def setup(w, names=names, prefix=prefix):
            at, ptrs = STRINGS, []
            for name in names + [prefix]:
                w.write(at, name.encode() + b"\0")
                ptrs.append(at)
                at += 32
            w.write(LIST, struct.pack(f"<{len(names)}I", *ptrs[:-1]))
            w.write(STRINGS + 0x1800, b"\xCC" * 256)
            F["prefix"] = ptrs[-1]
        out.append({"args": [LIST, len(names), STRINGS + 32 * len(names), STRINGS + 0x1800, size], "setup": setup})
    return out


def catcher_inputs():
    out = []
    for kc in (0, 1, 8, 0x21, 0x7FFFFFFF):
        out.append({"args": [0], "setup": lambda w, kc=kc: w.write(CLIENT_UI + 4, struct.pack("<i", kc))})
    return out


CASES = [
    {"name": "Con_AutoCompleteFromList", "ret": "void", "builds": SERVER, "inputs": list_inputs(300, 1778)},
    {"name": "Con_TokenizeInput", "ret": "cstr", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": glob_inputs(80, 1805)},
    {"name": "Con_AnySpaceAfterCommand", "ret": "bool", "builds": SERVER, "inputs": glob_inputs(80, 1821)},
    {"name": "Con_IsAutoCompleteMatch", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": match_inputs(500, 2029)},
    {"name": "Con_HasTooManyMatchesToShow", "ret": "bool", "builds": SERVER, "inputs": glob_inputs(40, 2358)},
    {"name": "Con_IsDvarCommand", "ret": "bool", "builds": SERVER,
     "inputs": [{"args": [STRINGS], "setup": (lambda w, c=c: w.write(STRINGS, c.encode() + b"\0"))}
                for c in ["set", "SETA", "sets", "Reset", "toggle", "togglep", "togglepx", "se", "", "map", "vstr"]]},
    {"name": "Con_CycleAutoComplete", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": glob_inputs(300, 2529, args=lambda r: [r.choice([-1, 1, 2, -3])])},
    {"name": "Con_CommitToAutoComplete", "ret": "bool", "builds": SERVER, "fakes": FAKES, "observe": SEEN,
     "inputs": glob_inputs(300, 2550)},
    {"name": "Con_CancelAutoComplete", "ret": "bool", "builds": SERVER, "inputs": glob_inputs(60, 2575)},
    {"name": "Con_AllowAutoCompleteCycling", "ret": "void", "builds": SERVER,
     "inputs": [{"args": [v]} for v in (0, 1)]},
    {"name": "Con_PageUp", "ret": "void", "builds": SERVER, "inputs": [paging(random.Random(i)) for i in range(80)]},
    {"name": "Con_PageDown", "ret": "void", "builds": SERVER,
     "inputs": [paging(random.Random(100 + i)) for i in range(80)]},
    {"name": "Con_Top", "ret": "void", "builds": SERVER, "inputs": [paging(random.Random(200 + i)) for i in range(80)]},
    {"name": "Con_Bottom", "ret": "void", "builds": SERVER,
     "inputs": [paging(random.Random(300 + i)) for i in range(20)]},
    {"name": "Con_IsActive", "ret": "bool", "builds": SERVER, "inputs": catcher_inputs()},
]


# --- toggling, resizing, closing and the console's draw entry points. The screen rectangle comes from the original
# ScrPlace_ApplyX/Y over a scrPlaceFullUnsafe set per case; the font's height (0 and below fire the assert, which
# is ignored; not 0, which then divides by zero in the original too) comes from the case; drawing the output and input lines, and finishing a pending line, are observed.
CLS, SCR_FULL_UNSAFE = 0x01237598, 0x0132FFD8
FIELD_WIDTH, CHAR_HEIGHT = 0x00D97038, 0x00D9703C
LINE_OFFSET, PREV_CHANNEL, OUTPUT_VISIBLE = 0x10238, 0x10240, 0x10244
D = {}
DRAW_FAKES = dict(FAKES, **{
    "R_TextHeight": lambda mu: D["fontHeight"], "Assert_MyHandler": lambda mu: 1,
    "Con_UpdateNotifyLine": lambda mu: None, "Con_DrawInput": lambda mu: None,
    "Con_DrawOuputWindow": lambda mu: None, "Sys_EnterCriticalSection": lambda mu: None,
    "Sys_LeaveCriticalSection": lambda mu: None})
DRAW_SEEN = dict(SEEN, **{
    "R_TextHeight": "i", "Assert_MyHandler": "siiss", "Con_UpdateNotifyLine": "iib", "Con_DrawInput": "i",
    "Con_DrawOuputWindow": "", "Sys_EnterCriticalSection": "i", "Sys_LeaveCriticalSection": "i"})


def draw_setup(r):
    p = {"font": r.choice([0, 0x00C0F000, 0x00C0F000]), "fontHeight": r.choice([16, 12, 7, 1, -3]),
         "catchers": r.choice([0, 1, 9, 2]), "flags": r.choice([0, 2, 3, 1]), "visible": r.choice([0, 1]),
         "lineOffset": r.choice([0, 0, 5]), "channel": r.choice([0, 2, 7]), "active": r.choice([0, 5, 300]),
         "scale": r.choice([1.0, 1.5, 0.75, 2.25]), "w": r.choice([640.0, 1920.0, 1279.0]),
         "h": r.choice([480.0, 1080.0, 719.0]), "fieldWidth": r.choice([612, 300]),
         "charHeight": r.choice([12.0, 16.0]), "matchIndex": r.choice([-1, 0, 2])}
    p["offset"] = r.choice([p["active"], p["active"] - 1, 0])

    def setup(w):
        D.clear()
        D.update(p)
        F.clear()
        F.update(prefixOnly=0)
        w.write(CLS + 0x89B0, struct.pack("<I", p["font"]))
        place = [0.0] * 31
        place[0], place[1] = p["scale"], p["scale"]                       # scaleVirtualToReal
        place[2], place[3] = p["scale"], p["scale"]                       # scaleVirtualToFull
        place[4], place[5] = 1 / p["scale"], 1 / p["scale"]               # scaleRealToVirtual
        place[14], place[15] = 0.0, 0.0                                   # realViewportBase
        place[16], place[17] = p["w"], p["h"]                             # realViewportSize
        place[18], place[19] = p["w"] / 2, p["h"] / 2                     # realViewportMid
        place[20], place[21], place[22], place[23] = 0.0, 0.0, p["w"], p["h"]  # realViewable
        place[30] = 1.0
        w.write(SCR_FULL_UNSAFE, struct.pack("<31f", *place))
        w.write(CLIENT_UI, struct.pack("<ii", p["flags"], p["catchers"]))
        w.write(CON + OUTPUT_VISIBLE, bytes([p["visible"]]))
        w.write(CON + LINE_OFFSET, struct.pack("<I", p["lineOffset"]))
        w.write(CON + PREV_CHANNEL, struct.pack("<i", p["channel"]))
        w.write(CON + WINDOW_ACTIVE, struct.pack("<i", p["active"]))
        w.write(CON + DISPLAY_OFFSET, struct.pack("<i", p["offset"]))
        w.write(FIELD_WIDTH, struct.pack("<i", p["fieldWidth"]))
        w.write(CHAR_HEIGHT, struct.pack("<f", p["charHeight"]))
        w.write(CONSOLE_FIELD, field_bytes("map mp_raid"))
        w.write(GLOB, b"choice".ljust(64, b"\0") + struct.pack("<ii", p["matchIndex"], 3))
    return setup


def draw_inputs(n, seed, args=lambda r: []):
    r = random.Random(seed)
    return [{"args": args(r), "setup": draw_setup(r)} for _ in range(n)]


CASES += [
    {"name": "Con_ToggleConsole", "ret": "void", "builds": SERVER, "inputs": draw_inputs(40, 213)},
    {"name": "Con_CheckResize", "ret": "void", "builds": SERVER, "fakes": DRAW_FAKES, "observe": DRAW_SEEN,
     "inputs": draw_inputs(200, 566)},
    {"name": "Con_ToggleConsoleOutput", "ret": "void", "builds": SERVER, "inputs": draw_inputs(10, 3186)},
    {"name": "Con_DrawSolidConsole", "ret": "void", "builds": SERVER, "fakes": DRAW_FAKES, "observe": DRAW_SEEN,
     "inputs": draw_inputs(150, 3306, args=lambda r: [0])},
    {"name": "Con_DrawConsole", "ret": "void", "builds": SERVER, "fakes": DRAW_FAKES, "observe": DRAW_SEEN,
     "inputs": draw_inputs(150, 3336, args=lambda r: [0])},
    {"name": "Con_Close", "ret": "void", "builds": SERVER, "fakes": DRAW_FAKES, "observe": DRAW_SEEN,
     "inputs": draw_inputs(100, 3372, args=lambda r: [0])},
]


# --- the output window: the box, the scroll bar, the text and the window. Each draw call is logged (journaled, so
# compared) with its arguments and the color's values: the color is passed by reference, a local of either side.
DRAW_LOG = OBJECTS + 0x8000
LINES, TEXT = OBJECTS + 0xA000, OBJECTS + 0xC000
WINDOW = 0x4  # con.consoleWindow
G = {}


def machine():
    import sys
    return sys.modules["__main__"].MACHINE


def log_call(mu, tag, floats, color_arg, ints=(), text_arg=None):
    """text_arg: an argument logged by its text (up to 24 bytes), not its address (a caller's local buffer)."""
    m = machine()
    n = struct.unpack("<I", bytes(mu.mem_read(DRAW_LOG, 4)))[0]
    color = bytes(mu.mem_read(arg(mu, color_arg), 16))
    entry = struct.pack("<I", tag) + b"".join(struct.pack("<I", arg(mu, i)) for i in floats + list(ints)) + color
    if text_arg is not None:
        entry += bytes(mu.mem_read(arg(mu, text_arg), 24)).split(b"\0")[0].ljust(24, b"\0")
    m.program_write(DRAW_LOG + 4 + n * 96, entry.ljust(96, b"\0"))
    m.program_write(DRAW_LOG, struct.pack("<I", n + 1))


WINDOW_FAKES = dict(DRAW_FAKES, **{
    "R_AddCmdDrawStretchPicInternal": lambda mu: log_call(mu, 1, list(range(8)), 8, [9]),
    "R_AddCmdDrawConsoleTextInternal": lambda mu: log_call(mu, 2, [5, 6, 7, 8], 9, [0, 1, 2, 3, 4, 10]),
    "SCR_DrawSmallStringExt": lambda mu: log_call(mu, 3, [0, 1], 3),
    "Dvar_GetVec4": lambda mu: mu.mem_write(arg(mu, 1), struct.pack("<4f", *G["colors"][arg(mu, 0)])),
    "Com_GetBuildNumber": lambda mu: 1234,
    "Sys_GetValue": lambda mu: SCRATCH + 0x80000 + 0x10000 * arg(mu, 0)})
WINDOW_SEEN = dict(DRAW_SEEN, **{"Dvar_GetVec4": "ix", "SCR_DrawSmallStringExt": "iisx", "Com_GetBuildNumber": ""})
BAR, SLIDER, WINDOW_COLOR = 0x0798766C, 0x079EF1DC, 0x079EF1A0


def window_setup(r):
    p = {"active": r.choice([0, 1, 10, 30, 31, 50, 1000, 1024]), "visible": r.choice([0, 1, 20, 30, 31]),
         "first": r.choice([0, 3, 1000, 1023]), "lineCount": 1024, "fontHeight": r.choice([16, 12, 7]),
         "min": (r.choice([4.0, 6.0, 0.0]), r.choice([4.0, 6.0])), "max": (r.choice([636.0, 1916.0]),
                                                                            r.choice([476.0, 1076.0])),
         "alphas": [r.choice([0.0, 0.75, 1.0]) for _ in range(3)]}
    p["offset"] = r.choice([p["active"], p["active"] - 1, p["visible"], 0, p["active"] // 2, p["visible"] - 3])

    def setup(w):
        F.clear()
        F.update(prefixOnly=0)
        D.clear()
        D.update(fontHeight=p["fontHeight"])
        G.clear()
        G["colors"] = {BAR: (0.5, 0.5, 0.5, p["alphas"][0]), SLIDER: (0.2, 0.4, 0.6, p["alphas"][1]),
                       WINDOW_COLOR: (0.1, 0.1, 0.1, p["alphas"][2])}
        for dvar in G["colors"]:
            w.write(dvar, struct.pack("<I", dvar))  # each dvar pointer names itself for the Dvar_GetVec4 fake
        w.write(DRAW_LOG, b"\0" * 4)
        w.write(CON + WINDOW, struct.pack("<IIIiii", LINES, 0, TEXT, 0x8000, p["lineCount"], 0))
        w.write(CON + WINDOW + 0x28, struct.pack("<ii", p["first"], p["active"]))
        for i in range(p["lineCount"]):
            w.write(LINES + 0x18 * i, struct.pack("<iiiiii", i, (i * 37) % 0x8000, i % 50, 0, 0, 0))
        w.write(CON + DISPLAY_OFFSET, struct.pack("<i", p["offset"]))
        w.write(CON + VISIBLE, struct.pack("<i", p["visible"]))
        w.write(CON + 0x10248, struct.pack("<i", p["fontHeight"]))
        w.write(CON + 0x10254, struct.pack("<4f", p["min"][0], p["min"][1], p["max"][0], p["max"][1]))
        w.write(CLS + 0x89A0, struct.pack("<I", 0x00C0D000))
        w.write(CLS + 0x89B0, struct.pack("<I", 0x00C0F000))
    return setup


def window_inputs(n, seed, args=lambda r: []):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        a = args(r)
        out.append({"args": a, "setup": window_setup(r)})
    return out


BOX_COLOR = OBJECTS + 0x9000


def box_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        color = (r.choice([0.0, 1.0, 0.3]), 0.5, r.choice([0.25, 2.0]), r.choice([0.0, 1.0, 0.5, -0.0]))
        base = window_setup(r)

        def setup(w, base=base, color=color):
            base(w)
            w.write(BOX_COLOR, struct.pack("<4f", *color))
        floats = [r.choice([0.0, 4.5, 100.0, -3.0]) for _ in range(4)]
        out.append({"args": [struct.unpack("<I", struct.pack("<f", f))[0] for f in floats] + [BOX_COLOR],
                    "setup": setup})
    return out


def float_args(r):
    return [struct.unpack("<I", struct.pack("<f", f))[0]
            for f in (r.choice([10.0, 6.5]), r.choice([42.0, 38.0]), r.choice([620.0, 1900.0, 30.0]),
                      r.choice([400.0, 1000.0, 12.0, 0.0]))]


CASES += [
    {"name": "ConDraw_Box", "ret": "void", "builds": SERVER, "fakes": WINDOW_FAKES, "observe": WINDOW_SEEN,
     "inputs": box_inputs(100, 1888)},
    {"name": "Con_DrawOutputScrollBar", "ret": "void", "builds": SERVER, "fakes": WINDOW_FAKES,
     "observe": WINDOW_SEEN, "inputs": window_inputs(300, 3193, float_args)},
    {"name": "Con_DrawOutputText", "ret": "void", "builds": SERVER, "fakes": WINDOW_FAKES, "observe": WINDOW_SEEN,
     "inputs": window_inputs(200, 3221, float_args)},
    {"name": "Con_DrawOuputWindow", "ret": "void", "builds": SERVER, "fakes": WINDOW_FAKES, "observe": WINDOW_SEEN,
     "inputs": window_inputs(200, 3270)},
]


# --- the input line's helpers: text at the pen (whole, limited, and moving past it), the input box, the prompt, the
# match counter over names and states, the string comparison, and the first argument's position.
GLOB_X, GLOB_Y, GLOB_FONT_H = 0x54, 0x58, 0x60
PEN = {}
INPUT_FAKES = dict(WINDOW_FAKES, **{
    "R_AddCmdDrawTextInternal": lambda mu: log_call(mu, 4, [3, 4, 5, 6, 7], 8, [1, 2, 9], text_arg=0),
    "R_TextWidth": lambda mu: PEN["width"], "Field_Draw": lambda mu: None})
INPUT_SEEN = dict(WINDOW_SEEN, **{"R_TextWidth": "isii", "Field_Draw": "iiiiiib"})


def pen_setup(r, text=None):
    p = {"x": r.choice([10.0, 6.5, 300.25]), "y": r.choice([10.0, 42.0]), "fh": r.choice([16.0, 12.0, 0.0]),
         "width": r.choice([0, 7, 150]), "text": text if text is not None else r.choice(["map", "", "x" * 40]),
         "color": (r.choice([1.0, 0.5]), 1.0, 0.0, r.choice([1.0, 0.0, 0.6])),
         "inputText": r.choice(["map", "m", "cg_f", "MAP_R"]), "matchIndex": r.choice([-1, 0, 1, 3]),
         "matchCount": r.choice([0, 1, 3]), "exact": r.choice([0, 1]), "prefixOnly": r.choice([0, 1]),
         "ignore": r.choice([0, 1]), "line": r.choice(["map mp_raid", "  set  cg_fov 90", "quit", "", "   ",
                                                       "a\tb", "x" * 250])}
    base = window_setup(r)

    def setup(w):
        base(w)
        F.clear()
        F.update(prefixOnly=p["prefixOnly"])
        PEN.clear()
        PEN.update(p)
        w.write(GLOB + GLOB_X, struct.pack("<2f", p["x"], p["y"]))
        w.write(GLOB + GLOB_FONT_H, struct.pack("<f", p["fh"]))
        w.write(STRINGS, p["text"].encode() + b"\0")
        w.write(STRINGS + 0x100, p["inputText"].encode() + b"\0")
        w.write(GLOB, b"prev".ljust(64, b"\0") + struct.pack("<ii", p["matchIndex"], p["matchCount"]))
        w.write(GLOB + 0x48, struct.pack("<Ii", STRINGS + 0x100, len(p["inputText"])))
        w.write(GLOB + 0x50, bytes([p["exact"]]))
        w.write(IGNORE_PREFIX_ONLY, bytes([p["ignore"]]))
        w.write(BOX_COLOR, struct.pack("<4f", *p["color"]))
        w.write(CONSOLE_FIELD, field_bytes(p["line"]))
    return setup


def pen_inputs(n, seed, args, names=None):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        text = r.choice(names) if names else None
        a = args(r)
        out.append({"args": a, "setup": pen_setup(r, text)})
    return out


MATCH_NAMES = ["map", "map_restart", "MAP", "mapname", "cg_fov", "m", "xmap", "ma"]
CASES += [
    {"name": "ConDrawInput_Text", "ret": "void", "builds": SERVER, "fakes": INPUT_FAKES, "observe": INPUT_SEEN,
     "inputs": pen_inputs(60, 1852, lambda r: [STRINGS, BOX_COLOR])},
    {"name": "ConDrawInput_TextLimitChars", "ret": "void", "builds": SERVER, "fakes": INPUT_FAKES,
     "observe": INPUT_SEEN, "inputs": pen_inputs(60, 1859, lambda r: [STRINGS, r.choice([0, 3, 100]), BOX_COLOR])},
    {"name": "ConDrawInput_TextAndOver", "ret": "void", "builds": SERVER, "fakes": INPUT_FAKES,
     "observe": INPUT_SEEN, "inputs": pen_inputs(80, 1879, lambda r: [0, STRINGS, BOX_COLOR])},
    {"name": "ConDrawInput_Box", "ret": "void", "builds": SERVER, "fakes": INPUT_FAKES, "observe": INPUT_SEEN,
     "inputs": pen_inputs(80, 1907, lambda r: [r.choice([0, 1, 2, 7]), BOX_COLOR])},
    {"name": "ConDrawInput_IncrMatchCounter", "ret": "void", "builds": SERVER, "fakes": INPUT_FAKES,
     "observe": INPUT_SEEN, "inputs": pen_inputs(300, 2073, lambda r: [STRINGS], MATCH_NAMES)},
    {"name": "ConDrawInput_CompareStrings", "ret": "int", "builds": SERVER,
     "inputs": [{"args": [STRINGS + 0x200, STRINGS + 0x204],
                 "setup": (lambda w, a=a, b=b: (w.write(STRINGS, a.encode() + b"\0" + b.encode() + b"\0"),
                                                w.write(STRINGS + 0x200, struct.pack("<II", STRINGS,
                                                                                     STRINGS + len(a) + 1))))}
                for a in ("map", "MAP", "", "b", "abc") for b in ("map", "Map_r", "", "a", "abd")]},
    {"name": "ConDrawInput_TextFieldFirstArgChar", "ret": "int", "builds": SERVER, "fakes": INPUT_FAKES,
     # lines with an argument only: without one the original reads past the line's end (B0075)
     "observe": INPUT_SEEN, "inputs": [
         {"args": [], "setup": (lambda w, line=line: w.write(CONSOLE_FIELD, field_bytes(line)))}
         for line in ["map mp_raid", "  set  cg_fov 90", "a\tb", "x" * 200 + " y", "map  ", "/map\tmp_x"]]},
    {"name": "Con_DrawInputPrompt", "ret": "void", "builds": SERVER, "fakes": INPUT_FAKES, "observe": INPUT_SEEN,
     "inputs": pen_inputs(30, 2352, lambda r: [0])},
]


# --- the completion hint: the two colorizers over choices and typed text (found, not found, repeated letters), the
# dvar and command match lines, a dvar description's line count, and the line drawn with the choice in it.
DVAR_OBJ, OUT_BUF = OBJECTS + 0xE000, OBJECTS + 0xF000
HINT_FAKES = dict(INPUT_FAKES, **{
    "Dvar_FindVar": lambda mu: DVAR_OBJ, "Dvar_GetVariantString": lambda mu: STRINGS + 0x300,
    "Dvar_GetDescription": lambda mu: STRINGS + 0x400 if PEN["desc"] is not None else 0,
    "Field_DrawTextOverride": lambda mu: None})
HINT_SEEN = dict(INPUT_SEEN, **{"Dvar_FindVar": "s", "Dvar_GetVariantString": "i", "Dvar_GetDescription": "i",
                                "Field_DrawTextOverride": "iiiiiisiib"})
CHOICES = ["map_restart", "mapname", "cg_fov", "MAP", "sv_maprotation", "m", "xyz", "a" * 60]
TYPED = ["map", "m", "MAP", "fov", "mr", "zz", "rot", "sv_m"]


def hint_setup(r, choice=None, typed=None):
    p = {"choice": choice or r.choice(CHOICES), "typed": typed or r.choice(TYPED),
         "value": r.choice(["1", "", "a long value " * 4]), "desc": r.choice([None, "", "one", "a\nb\nc", "\n\n"]),
         "prefixOnly": r.choice([0, 1]), "ignore": r.choice([0, 1]), "orig": r.choice(["set", "seta", "x" * 30])}
    base = pen_setup(r)

    def setup(w):
        base(w)
        F["prefixOnly"] = p["prefixOnly"]
        PEN.update(desc=p["desc"])
        w.write(GLOB, p["choice"].encode()[:63].ljust(64, b"\0"))
        w.write(STRINGS, p["choice"].encode() + b"\0")
        w.write(STRINGS + 0x100, p["typed"].encode() + b"\0")
        w.write(GLOB + 0x48, struct.pack("<Ii", STRINGS + 0x100, len(p["typed"])))
        w.write(STRINGS + 0x300, p["value"].encode() + b"\0")
        w.write(STRINGS + 0x400, (p["desc"] or "").encode() + b"\0")
        w.write(STRINGS + 0x500, p["orig"].encode() + b"\0")
        w.write(IGNORE_PREFIX_ONLY, bytes([p["ignore"]]))
        w.write(OUT_BUF, b"\xCC" * 256)
    return setup


def hint_inputs(n, seed, args):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        a = args(r)
        out.append({"args": a, "setup": hint_setup(r)})
    return out


def desc_inputs():
    out = []
    for desc in ["", "one", "a\nb\nc", "\n\n", "x" * 300 + "\n"]:
        def setup(w, desc=desc):
            PEN.clear()
            PEN.update(desc=desc)
            w.write(STRINGS + 0x400, desc.encode() + b"\0")
        out.append({"args": [DVAR_OBJ], "setup": setup})
    return out


CASES += [
    {"name": "Con_GetAutoCompleteColorCodedStringDiscontiguous", "ret": "int", "builds": SERVER,
     "fakes": HINT_FAKES, "observe": HINT_SEEN,
     "inputs": hint_inputs(200, 1924, lambda r: [STRINGS, STRINGS + 0x100, r.choice([1, 3]), OUT_BUF])},
    {"name": "Con_GetAutoCompleteColorCodedStringContiguous", "ret": "int", "builds": SERVER,
     "fakes": HINT_FAKES, "observe": HINT_SEEN,
     "inputs": hint_inputs(200, 1971, lambda r: [STRINGS, STRINGS + 0x100, r.choice([1, 3]), OUT_BUF])},
    {"name": "ConDrawInput_DvarMatch", "ret": "void", "builds": SERVER, "fakes": HINT_FAKES, "observe": HINT_SEEN,
     "inputs": hint_inputs(200, 2086, lambda r: [STRINGS])},
    {"name": "ConDrawInput_GetDvarDescriptionLines", "ret": "int", "builds": SERVER, "fakes": HINT_FAKES,
     "observe": HINT_SEEN, "inputs": desc_inputs()},
    {"name": "ConDrawInput_CmdMatch", "ret": "void", "builds": SERVER, "fakes": HINT_FAKES, "observe": HINT_SEEN,
     "inputs": hint_inputs(150, 2321, lambda r: [STRINGS])},
    {"name": "Con_DrawAutoCompleteChoice", "ret": "void", "builds": SERVER, "fakes": HINT_FAKES,
     "observe": HINT_SEEN, "inputs": hint_inputs(250, 2333, lambda r: [0, r.choice([0, 1]), STRINGS + 0x500])},
]


# --- a command's argument completion: the files (by the original's qsort and Com_StripExtension) matching the typed
# argument, in a hint box under it; up to and past 16 matches and 1 KB of names; the single-command view leading to
# it. Text widths depend on the text (so the widest match sets the box).
HINT_BOX = 0x079EF24C
FILES = OBJECTS + 0x10000
A = {}


def text_width(mu):
    text, max_chars = arg(mu, 1), arg(mu, 2)
    n, width = 0, 0
    while True:
        c = mu.mem_read(text + n, 1)[0]
        if not c or (max_chars and n >= max_chars):
            return width
        width += 5 + c % 4
        n += 1


def file_list(mu):
    mu.mem_write(arg(mu, 1), struct.pack("<i", A["count"]))
    return FILES


ARG_FAKES = dict(HINT_FAKES, **{
    "R_TextWidth": text_width, "Cmd_Argv": lambda mu: STRINGS + 0x600 if arg(mu, 0) == 1 else STRINGS + 0x700,
    "Cmd_Argc": lambda mu: A["argc"], "Cmd_GetAutoCompleteFileList": file_list, "Sys_FreeFileList": lambda mu: None})
ARG_SEEN = dict(HINT_SEEN, **{"Cmd_Argv": "i", "Cmd_Argc": "", "Cmd_GetAutoCompleteFileList": "sxi",
                              "Sys_FreeFileList": "i"})
FILE_NAMES = ["mp_raid.ff", "mp_nuketown_2020.ff", "MP_Hijacked", "mp_carrier.ff", "zm_tomb.ff", "mp_dockside",
              "mp_raid_patch.ff", "readme.txt", "mp_" + "x" * 300 + ".ff"]


def arg_setup(r):
    names = [r.choice(FILE_NAMES) for _ in range(r.choice([0, 1, 3, 15, 16, 17, 40]))]
    p = {"names": names, "count": len(names), "prefix": r.choice(["", "mp", "MP_r", "mp_raid", "zm", "q"]),
         "argc": r.choice([1, 2, 2, 3]), "line": r.choice(["map mp_r", "  map   mp", "devmap x"]),  # an argument: B0075
         "exact": r.choice([0, 1]), "typed": r.choice(["map", "ma", "devmap"]), "cmd": r.choice(["map", "mapx"])}
    base = pen_setup(r)

    def setup(w):
        base(w)
        F["prefixOnly"] = 0
        A.clear()
        A.update(p)
        G["colors"][HINT_BOX] = (0.2, 0.2, 0.3, 0.9)
        w.write(HINT_BOX, struct.pack("<I", HINT_BOX))
        at, ptrs = FILES + 0x400, []
        for name in names:
            w.write(at, name.encode() + b"\0")
            ptrs.append(at)
            at += len(name) + 1
        if ptrs:
            w.write(FILES, struct.pack(f"<{len(ptrs)}I", *ptrs))
        w.write(STRINGS + 0x600, p["prefix"].encode() + b"\0")
        w.write(STRINGS + 0x700, p["cmd"].encode() + b"\0")
        w.write(STRINGS, p["cmd"].encode() + b"\0")
        w.write(STRINGS + 0x100, p["typed"].encode() + b"\0")
        w.write(GLOB + 0x48, struct.pack("<Ii", STRINGS + 0x100, len(p["typed"])))
        w.write(GLOB + 0x50, bytes([p["exact"]]))
        w.write(GLOB + 0x5C, struct.pack("<f", 10.0))  # leftX
        w.write(CONSOLE_FIELD, field_bytes(p["line"]))
    return setup


def arg_inputs(n, seed, args):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        a = args(r)
        out.append({"args": a, "setup": arg_setup(r)})
    return out


CASES += [
    {"name": "ConDrawInput_AutoCompleteArg", "ret": "void", "builds": SERVER, "fakes": ARG_FAKES,
     "observe": ARG_SEEN, "inputs": arg_inputs(300, 2124, lambda r: [0, FILES, r.choice([0, 1, 3, 16, 17, 40])])},
    {"name": "ConDrawInput_DetailedCmdMatch", "ret": "void", "builds": SERVER, "fakes": ARG_FAKES,
     "observe": ARG_SEEN, "inputs": arg_inputs(250, 2287, lambda r: [0, STRINGS])},
]


# --- a single dvar's detail: value, latched and default values, description (none, one line, many), domain lines,
# and for an enum with its value being typed, the values it completes to.
def domain(mu):
    out = arg(mu, 0)  # the hidden result pointer (DvarLimits is returned by value)
    mu.mem_write(out, struct.pack("<4I", 3, FILES, 0, 0))
    return out


def domain_lines(mu):
    machine().program_write(arg(mu, 7), struct.pack("<i", A["infoLines"]))
    mu.mem_write(arg(mu, 5), A["info"].encode() + b"\0")
    return arg(mu, 5)


DVAR_FAKES = dict(ARG_FAKES, **{
    "Dvar_HasLatchedValue": lambda mu: A["latched"], "Dvar_DisplayableValue": lambda mu: STRINGS + 0x800,
    "Dvar_DisplayableLatchedValue": lambda mu: STRINGS + 0x840, "Dvar_DisplayableResetValue": lambda mu: STRINGS + 0x880,
    "Dvar_GetType": lambda mu: A["type"], "Dvar_GetDomain": domain, "Dvar_DomainToString_GetLines": domain_lines,
    "Dvar_GetDomainEnumStringCount": lambda mu: A["count"], "Dvar_GetDomainEnumStrings": lambda mu: FILES})
DVAR_SEEN = dict(ARG_SEEN, **{"Dvar_HasLatchedValue": "i", "Dvar_GetType": "i", "Dvar_GetDomain": "xi",
                              "Dvar_DomainToString_GetLines": "iiiiixix", "Dvar_GetDomainEnumStringCount": "i"})


def dvar_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        base = arg_setup(r)
        q = {"latched": r.choice([0, 1]), "type": r.choice([7, 7, 0, 5, 6]), "infoLines": r.choice([0, 1, 3]),
             "info": r.choice(["Domain is any integer", "", "one of:\n  a\n  b"]),
             "desc": r.choice([None, "", "one line", "\n".join("line" for _ in range(r.choice([2, 8, 9, 17])))])}

        def setup(w, base=base, q=q):
            base(w)
            A.update(q)
            PEN.update(desc=q["desc"])
            w.write(STRINGS + 0x400, (q["desc"] or "").encode() + b"\0")
            for at, text in ((0x800, "90"), (0x840, "65"), (0x880, "80")):
                w.write(STRINGS + at, text.encode() + b"\0")
        out.append({"args": [0, STRINGS], "setup": setup})
    return out


CASES += [
    {"name": "ConDrawInput_DetailedDvarMatch", "ret": "void", "builds": SERVER, "fakes": DVAR_FAKES,
     "observe": DVAR_SEEN, "inputs": dvar_inputs(300, 2209)},
]


# --- Con_DrawInput: the whole input area. The original Cmd_ForEach and Dvar_ForEachName (both overloads) walk a
# command list and a sorted dvar array laid out here; the line is tokenized by the original's tokenizer. Lines
# empty, partial, exact, after a dvar command, with arguments; prefix-only on or off; few, one or too many matches;
# a completion choice cycled to or not.
CMD_FUNCTIONS, SORTED_DVARS, DVAR_COUNT = 0x01D4F494, 0x07987690, 0x079EF020
INPUT_BOX = 0x07987214
CMD_NODES, DVAR_NODES = OBJECTS + 0x14000, OBJECTS + 0x15000
CMDS = ["map", "map_restart", "map_rotate", "fast_restart", "quit", "kick", "devmap", "say"]
DVARS = ["mapname", "g_gametype", "cg_fov", "cg_fovScale", "sv_hostname", "name", "map_spawn", "fov"]
FULL_FAKES = {k: v for k, v in DVAR_FAKES.items() if k not in ("Cmd_Argv", "Cmd_Argc", "Dvar_FindVar")}
FULL_FAKES.update({"Sys_IsMainThread": lambda mu: 1, "Com_GetBuildName": lambda mu: STRINGS + 0x900,
                   "Dvar_Sort": lambda mu: None, "Dvar_FindVar": lambda mu: DVAR_OBJ, "Cmd_EndTokenizedString": None})
del FULL_FAKES["Cmd_EndTokenizedString"]
del FULL_FAKES["Con_DrawInput"]  # the draw entry points' cases fake it; here it is under test
for name in ("Con_DrawInputPrompt", "Con_DrawAutoCompleteChoice"):
    FULL_FAKES.pop(name, None)
FULL_SEEN = {k: v for k, v in DVAR_SEEN.items() if k not in ("Cmd_Argv", "Cmd_Argc")}


def full_setup(r):
    line = r.choice(["", "m", "map", "map ", "ma", "MAP_R", "set cg_f", "seta ", "set na", "reset g_g",
                     "fov", "map mp_r", "x", "/cg_fov 9", "say hi", "zzz"])
    cmds = r.sample(CMDS, r.randint(1, len(CMDS)))
    dvars = sorted(r.sample(DVARS, r.randint(1, len(DVARS))), key=str.lower)
    q = {"maxShown": r.choice([0, 1, 2, 24]), "matchIndex": r.choice([-1, -1, 0, 1, 5]),
         "prefixOnly": r.choice([0, 1])}
    base = dvar_inputs(1, r.randint(0, 10 ** 6))[0]["setup"]

    def setup(w):
        base(w)
        F["prefixOnly"] = q["prefixOnly"]
        A["argc"] = 0
        w.write(CONSOLE_FIELD, field_bytes(line))
        w.write(STRINGS + 0x900, b"t6mp\0")
        at, nodes = STRINGS + 0xA00, []
        head = 0
        for i, name in reversed(list(enumerate(cmds))):
            w.write(at, name.encode() + b"\0")
            w.write(CMD_NODES + 0x20 * i, struct.pack("<II", head, at))
            head = CMD_NODES + 0x20 * i
            at += 32
        w.write(CMD_FUNCTIONS, struct.pack("<I", head))
        for i, name in enumerate(dvars):
            w.write(at, name.encode() + b"\0")
            w.write(DVAR_NODES + 0x20 * i, struct.pack("<I", at))
            w.write(SORTED_DVARS + 4 * i, struct.pack("<I", DVAR_NODES + 0x20 * i))
            at += 32
        w.write(DVAR_COUNT, struct.pack("<i", len(dvars)))
        w.write(MAX_SHOWN, struct.pack("<i", q["maxShown"]))
        w.write(GLOB + 0x40, struct.pack("<i", q["matchIndex"]))
        G["colors"][INPUT_BOX] = (0.1, 0.2, 0.3, 1.0)
        G["colors"][HINT_BOX] = (0.2, 0.2, 0.3, 0.9)
        w.write(INPUT_BOX, struct.pack("<I", INPUT_BOX))
        w.write(CLIENT_UI + 4, struct.pack("<i", r_catchers))
    r_catchers = r.choice([1, 1, 1, 0])
    return setup


CASES += [
    {"name": "Con_DrawInput", "ret": "void", "builds": SERVER, "fakes": FULL_FAKES, "observe": FULL_SEEN,
     "inputs": [{"args": [0], "setup": full_setup(random.Random(2382 + i))} for i in range(400)]},
]


# --- message windows: clearing, dropping the oldest line (the console's own window keeps its scroll position), and
# whether new text runs over the oldest line in the circular buffer, over windows of every fill, position and wrap.
CONSOLE_WINDOW = CON + 0x4
OTHER_WINDOW = OBJECTS + 0x16000
MSG_LINES, MSG_MESSAGES = OBJECTS + 0x17000, OBJECTS + 0x18000
GAMEMSG_WINDOWS = CON + 0x10264 + 0x2000
FIX_FAKES = {"CL_ConsolePrint": lambda mu: None, "Com_LocalClients_GetPrimary": lambda mu: 0,
             "Assert_MyHandler": lambda mu: 1}
FIX_SEEN = {"CL_ConsolePrint": "iisiii", "Assert_MyHandler": "siiss"}


def window_state(r, where):
    line_count = r.choice([1, 4, 12, 100, 1024])
    size = r.choice([1024, 2048, 4096, 32768, 1000])
    p = {"lineCount": line_count, "size": size, "textBufPos": r.randint(0, size - 1),
         "first": r.randint(0, line_count - 1), "active": r.choice([0, 1, line_count // 2, line_count]),
         "firstPos": r.randint(0, size - 1), "msgIndex": r.randint(0, 50), "visible": r.choice([0, 10, 31, 2000]),
         "offset": r.choice([0, 5, 31, 600])}
    p["first"] = min(p["first"], line_count - 1) if p["active"] < line_count else 0

    def setup(w):
        w.write(where, struct.pack("<IIIiiiiiiiiii", MSG_LINES, MSG_MESSAGES, TEXT, p["size"], p["lineCount"], 0,
                                   0, 0, 0, p["textBufPos"], p["first"], p["active"], p["msgIndex"]))
        w.write(MSG_LINES + 0x18 * p["first"], struct.pack("<ii", 0, p["firstPos"]))
        w.write(CON + VISIBLE, struct.pack("<i", p["visible"]))
        w.write(CON + DISPLAY_OFFSET, struct.pack("<i", p["offset"]))
        w.write(CON + LINE_OFFSET, struct.pack("<I", 7))
        for i in range(4):
            w.write(GAMEMSG_WINDOWS + 0x34 * i, struct.pack("<III", MSG_LINES, MSG_MESSAGES, TEXT) + b"\x01" * 40)
    return setup


def window_inputs(n, seed, args, where=None):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        at = where if where is not None else r.choice([CONSOLE_WINDOW, OTHER_WINDOW])
        a = args(r, at)
        out.append({"args": a, "setup": window_state(r, at)})
    return out


CASES += [
    {"name": "Con_ClearMessageWindow", "ret": "void", "builds": SERVER, "fakes": FIX_FAKES, "observe": FIX_SEEN,
     "inputs": window_inputs(40, 526, lambda r, at: [at])},
    {"name": "Con_ClearNotify", "ret": "void", "builds": SERVER, "fakes": FIX_FAKES, "observe": FIX_SEEN,
     "inputs": window_inputs(10, 544, lambda r, at: [0])},
    {"name": "Con_Clear_f", "ret": "void", "builds": SERVER, "fakes": FIX_FAKES, "observe": FIX_SEEN,
     "inputs": window_inputs(20, 631, lambda r, at: [], CONSOLE_WINDOW)},
    {"name": "Con_FreeFirstMessageWindowLine", "ret": "void", "builds": SERVER, "fakes": FIX_FAKES,
     "observe": FIX_SEEN, "inputs": window_inputs(300, 786, lambda r, at: [at])},
    {"name": "Con_NeedToFreeMessageWindowLine", "ret": "bool", "builds": SERVER, "fakes": FIX_FAKES,
     "observe": FIX_SEEN, "inputs": window_inputs(500, 809, lambda r, at: [at, r.choice([0, 1, 10, 200, 999, 4096])])},
    {"name": "CL_ConsoleFixPosition", "ret": "void", "builds": SERVER, "fakes": FIX_FAKES, "observe": FIX_SEEN,
     "inputs": window_inputs(20, 1454, lambda r, at: [], CONSOLE_WINDOW)},
]


# --- printing: the destination window, the typewriter timing (lines typed out letter by letter: which one is
# latest, how many letters show, how long it lasts, when the next may start) and CL_ConsolePrint's gate. Text with
# color codes (^1, ^F, ^^) and lines wrapping round the circular buffer; the server time behind clients.
CLIENTS_PTR, MAX_LOCAL, CLIENT_ACTIVE = 0x01237588, 0x01237580, OBJECTS + 0x20000
PRINT_SPEED, DECAY_START, DECAY_DURATION, NOPRINT = 0x07986E10, 0x07987264, 0x07987258, 0x079EF1E4
T = {}


def dvar_int(mu):
    return T["ints"].get(arg(mu, 0), 0)


PRINT_FAKES = dict(FIX_FAKES, **{
    "Dvar_GetInt": dvar_int, "Dvar_GetBool": lambda mu: T["noprint"], "Con_OneTimeInit": lambda mu: None,
    "Con_IsChannelVisible": lambda mu: T["visible"], "CL_ConsolePrint_AddLine": lambda mu: 0,
    "Sys_EnterCriticalSection": lambda mu: None, "Sys_LeaveCriticalSection": lambda mu: None})
PRINT_SEEN = dict(FIX_SEEN, **{"Dvar_GetInt": "i", "Con_OneTimeInit": "", "Con_IsChannelVisible": "iii",
                               "CL_ConsolePrint_AddLine": "iisiibi", "Sys_EnterCriticalSection": "i",
                               "Sys_LeaveCriticalSection": "i"})
TEXTS = ["hello", "^1red^7 white", "^^x", "^Fflash", "a^", "^", "^9^0", "x" * 60]


def print_state(r):
    line_count = r.choice([4, 12, 100])
    size = r.choice([1024, 2048])
    lines = []
    for i in range(line_count):
        text = r.choice(TEXTS)
        lines.append((i, r.randint(0, size - 1), len(text), r.randint(0, 100000), 0, r.choice([0, 1, 1, 3, 2]), text))
    p = {"lineCount": line_count, "size": size, "first": r.randint(0, line_count - 1),
         "active": r.choice([0, 1, line_count // 2, line_count]), "lines": lines,
         "serverTime": r.choice([0, 5000, 100000, 100100]), "maxLocal": 1,  # at least one local client, as the game always has
         "ints": {PRINT_SPEED: r.choice([0, 30, 50]), DECAY_START: r.choice([0, 700, 7000]),
                  DECAY_DURATION: r.choice([0, 500, 1000])},
         "noprint": r.choice([0, 0, 1]), "visible": r.choice([0, 1]), "initialized": r.choice([0, 1, 1])}

    def setup(w):
        T.clear()
        T.update(p)
        w.write(CONSOLE_WINDOW, struct.pack("<IIIiiiiiiiiii", MSG_LINES, MSG_MESSAGES, TEXT, p["size"],
                                             p["lineCount"], 0, 0, 0, 0, 0, p["first"], p["active"], 0))
        buf = bytearray(b"z" * p["size"])
        for i, (mi, pos, n, start, sound, flags, text) in enumerate(p["lines"]):
            w.write(MSG_LINES + 0x18 * i, struct.pack("<iiiiii", mi, pos, n, start, sound, flags))
            for k, c in enumerate(text.encode()):
                buf[(pos + k) % p["size"]] = c
        w.write(TEXT, bytes(buf))
        w.write(CLIENTS_PTR, struct.pack("<I", CLIENT_ACTIVE))
        w.write(MAX_LOCAL, struct.pack("<i", p["maxLocal"]))
        w.write(CLIENT_ACTIVE + 0x2AA4, struct.pack("<i", p["serverTime"]))
        w.write(CON, struct.pack("<i", p["initialized"]))
        w.write(STRINGS, b"some text\n\0")
    return setup


def print_inputs(n, seed, args):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        a = args(r)
        out.append({"args": a, "setup": print_state(r)})
    return out


CASES += [
    {"name": "LatestActiveTypewrittenLineIdx", "ret": "int", "builds": SERVER, "fakes": PRINT_FAKES,
     "observe": PRINT_SEEN, "inputs": print_inputs(200, 879, lambda r: [CONSOLE_WINDOW])},
    {"name": "PrintableCharsCount", "ret": "int", "builds": SERVER, "fakes": PRINT_FAKES, "observe": PRINT_SEEN,
     "inputs": print_inputs(300, 901, lambda r: [CONSOLE_WINDOW, MSG_LINES + 0x18 * r.randint(0, 3)])},
    {"name": "PrintTimeTotal", "ret": "int", "builds": SERVER, "fakes": PRINT_FAKES, "observe": PRINT_SEEN,
     "inputs": print_inputs(200, 940, lambda r: [CONSOLE_WINDOW, MSG_LINES + 0x18 * r.randint(0, 3)])},
    {"name": "GetNextValidPrintTimeForLine", "ret": "int", "builds": SERVER, "fakes": PRINT_FAKES,
     "observe": PRINT_SEEN, "inputs": print_inputs(300, 982, lambda r: [0, CONSOLE_WINDOW, r.choice([0, 1, 2, 3])])},
    {"name": "Con_GetDestWindow", "ret": "int", "builds": SERVER, "fakes": PRINT_FAKES, "observe": PRINT_SEEN,
     "inputs": [{"args": [0, d]} for d in range(7)]},
    {"name": "CL_ConsolePrint", "ret": "void", "builds": SERVER, "fakes": PRINT_FAKES, "observe": PRINT_SEEN,
     "inputs": print_inputs(100, 1387, lambda r: [0, r.choice([0, 1, 8, 9]), STRINGS, r.choice([0, 3000]),
                                                  r.choice([0, 400]), r.choice([0, 1, 0x20])])},
]


# --- CL_ConsolePrint_AddLine: text split into the console's lines. The wrap position comes from a fake measuring each
# character (5 + its code % 4 pixels) within the room left; each finished line is logged with the line being built
# (con.textTempLine up to lineOffset), so the lines produced are compared. Newlines, color codes, ^^, ^H/^I icons,
# long words, spaces at a wrap, every channel kind, a line already started, nested calls.
TEMP_LINE, LINE_OFFSET_FIELD, PREV_CHANNEL_FIELD = CON + 0x10038, CON + 0x10238, CON + 0x10240
CALL_DEPTH, LINE_LOG = 0x0122DA80, OBJECTS + 0x22000


def wrap_position(mu):
    text, size, width = arg(mu, 0), struct.unpack("<i", struct.pack("<I", arg(mu, 1)))[0], arg(mu, 2)
    n, used = 0, 0
    while True:
        c = mu.mem_read(text + n, 1)[0]
        if not c or n >= size - 1:
            return text + n
        w = 5 + c % 4
        if used + w > width and n:
            return text + n
        used += w
        n += 1


def notify_line(mu):
    m = machine()
    k = struct.unpack("<I", bytes(mu.mem_read(LINE_LOG, 4)))[0]
    offset = struct.unpack("<I", bytes(mu.mem_read(LINE_OFFSET_FIELD, 4)))[0]
    line = bytes(mu.mem_read(TEMP_LINE, min(offset, 520)))
    from unicorn import x86_const as x86
    # the flags: in ESI for the original (link-time code generation), on the stack for the reconstruction's copy
    at_original = mu.reg_read(x86.UC_X86_REG_EIP) == 0x004F4CA0
    flags = mu.reg_read(x86.UC_X86_REG_ESI) if at_original else arg(mu, 3)
    entry = struct.pack("<iiiI", arg(mu, 0), arg(mu, 1), arg(mu, 2) & 0xFF, flags) + line
    m.program_write(LINE_LOG + 4 + k * 0x240, entry.ljust(0x240, b"\0"))
    m.program_write(LINE_LOG, struct.pack("<I", k + 1))


ADDLINE_FAKES = dict(PRINT_FAKES, **{
    "R_TextLineWrapPosition": wrap_position, "Con_UpdateNotifyLine": notify_line,
    "Con_UpdateNotifyMessage": lambda mu: None, "UI_GetFontHandle": lambda mu: 0x00C0E000,
    "R_NormalizedTextScale": lambda mu: 0.5,
    "Sys_GetValue": lambda mu: SCRATCH + 0x80000 + 0x10000 * arg(mu, 0)})  # va, in an assert's message
del ADDLINE_FAKES["CL_ConsolePrint_AddLine"]  # CL_ConsolePrint's cases fake it; here it is under test
ADDLINE_SEEN = dict(PRINT_SEEN, **{"R_TextLineWrapPosition": "xiixf", "Con_UpdateNotifyMessage": "iiii",
                                   "UI_GetFontHandle": "iif"})


def icon(code, name):
    return "^" + code + "\x10\x10" + chr(len(name)) + name


ADD_TEXTS = ["hello\n", "hello", "a\nb\nc\n", "^1red ^7white\n", "^^caret", "^Fflash\n", "^9", "^",
             "word " * 30 + "\n", "averyveryverylongwordwithoutanyspacesatall" * 3, "x  " * 40, "\n", "\n\n",
             "end^", "say " + icon("H", "ui_icon") + " done\n", icon("I", "x") + "\n", "^2" + "z" * 120 + "\n",
             "trailing   \n   leading", ""]


def addline_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        text = r.choice(ADD_TEXTS)
        # 511: no room left in the line, so the text breaks before its first character
        p = {"text": text, "lineOffset": r.choice([0, 0, 3, 40, 500, 511]), "prev": r.choice([0, 2, 7]),
             "atBottom": r.choice([0, 1]),
             "depth": r.choice([0, 0, 0, 1]), "visibleWidth": r.choice([300, 600, 60]),
             "font": r.choice([0x00C0F000, 0x00C0F000, 0])}
        args = [0, r.choice([0, 1, 2, 3, 4, 5, 6, 9]), STRINGS, r.choice([0, 3000]), r.choice([0, 0, 80, 200]),
                ord(r.choice("7712")), r.choice([0, 1, 0x40])]

        def setup(w, p=p):
            base = print_state(random.Random(1))
            base(w)
            w.write(STRINGS, p["text"].encode("latin-1") + b"\0")
            w.write(LINE_LOG, b"\0" * 4)
            w.write(TEMP_LINE, b"pre" * 200)
            w.write(LINE_OFFSET_FIELD, struct.pack("<I", p["lineOffset"]))
            w.write(PREV_CHANNEL_FIELD, struct.pack("<i", p["prev"]))
            w.write(CALL_DEPTH, struct.pack("<i", p["depth"]))
            w.write(CON + 0x10250, struct.pack("<i", p["visibleWidth"]))
            w.write(CLS + 0x89B0, struct.pack("<I", p["font"]))
            # three output lines, shown from the bottom (displayLineOffset one short of them) or scrolled back
            w.write(CONSOLE_WINDOW + 0x2C, struct.pack("<i", 3))
            w.write(CON + DISPLAY_OFFSET, struct.pack("<i", 2 if p["atBottom"] else 0))
        out.append({"args": args, "setup": setup})
    return out


CASES += [
    {"name": "CL_ConsolePrint_AddLine", "ret": "int", "builds": SERVER, "fakes": ADDLINE_FAKES,
     "observe": ADDLINE_SEEN, "inputs": addline_inputs(600, 1219)},
]


# --- notify lines: message timing per window (defaults by window), copying the line being built into a window's
# circular buffer (wrapping, dropping lines it runs over, then a newline), a line kept or replaced, lines scrolled off
# past a window's padding fading out, and the fan-out to every window showing the channel (developer only for the
# errors). Each window has its own lines, messages and text; visibility per destination comes from the case.
MESSAGE_BUFFER = CON + 0x10264
WINDOWS = {"console": CON + 0x4, "minicon": MESSAGE_BUFFER + 0x36D0, "error": MESSAGE_BUFFER + 0x4784}
for i in range(4):
    WINDOWS[f"game{i}"] = MESSAGE_BUFFER + 0x2000 + 0x34 * i
WINDOW_DATA = OBJECTS + 0x30000  # each window's lines, messages and text, 0x2000 apart
MINICON_TIME, ERROR_TIME, DEVELOPER, GAME_MSG_TIMES = 0x079EF2A0, 0x079875C8, 0x01DA5EC4, 0x01218620
N = {}


def dvar_float(mu):
    return N["floats"].get(arg(mu, 0), 0.0)


NOTIFY_FAKES = dict(PRINT_FAKES, **{
    "Con_IsChannelOpen": lambda mu: 1, "Con_IsChannelVisible": lambda mu: (N["visible"] >> arg(mu, 0)) & 1,
    "Dvar_GetFloat": dvar_float, "Dvar_GetInt": lambda mu: N["ints"].get(arg(mu, 0), 0)})
for name in ("Con_UpdateNotifyLine", "Con_UpdateNotifyMessage"):
    NOTIFY_FAKES.pop(name, None)
NOTIFY_SEEN = dict(PRINT_SEEN, **{"Con_IsChannelVisible": "iii", "Dvar_GetFloat": "i"})


def notify_state(r):
    p = {"visible": r.randint(0, 127), "developer": r.choice([0, 1]), "lineOffset": r.choice([0, 1, 5, 200, 511]),
         "floats": {}, "windows": {}, "serverTime": r.choice([0, 5000, 100000]),
         "texts": r.choice(["hello world", "^1red", "x" * 300]), "displayOffset": r.choice([0, 3, 40])}
    for k, (name, at) in enumerate(WINDOWS.items()):
        line_count = r.choice([4, 12, 100])
        size = r.choice([512, 1024])
        p["windows"][name] = {"at": at, "base": WINDOW_DATA + 0x8000 * k, "lineCount": line_count, "size": size,
                              "pos": r.randint(0, size - 1), "first": r.randint(0, line_count - 1),
                              "active": r.choice([0, 1, line_count // 2, line_count]),
                              "msgIndex": r.randint(0, line_count - 1), "padding": r.choice([0, 0, 2, -3]),
                              "fadeOut": r.choice([0, 500]),
                              "lineFlags": [r.choice([0, 1]) for _ in range(line_count)],
                              "linePos": [r.randint(0, size - 1) for _ in range(line_count)],
                              "msgTimes": [(r.randint(0, 9000), r.randint(0, 200000)) for _ in range(line_count)]}
    floats = {MINICON_TIME: r.choice([4.0, 0.5, 0.0005, 2.4999]), ERROR_TIME: r.choice([5.0, 0.0])}
    for i in range(4):
        floats[GAME_MSG_TIMES + 4 * i] = r.choice([5.0, 1.25, 0.0])
    p["floats"] = floats
    p["ints"] = {DEVELOPER: p["developer"], PRINT_SPEED: r.choice([0, 30]), DECAY_START: 700, DECAY_DURATION: 500}

    def setup(w):
        N.clear()
        N.update(p)
        T.clear()
        T.update(ints=p["ints"], noprint=0, visible=1)
        for dvar in list(floats) + [DEVELOPER, PRINT_SPEED, DECAY_START, DECAY_DURATION]:
            if dvar in (GAME_MSG_TIMES, GAME_MSG_TIMES + 4, GAME_MSG_TIMES + 8, GAME_MSG_TIMES + 12):
                w.write(dvar, struct.pack("<I", dvar))  # each array slot points at itself: the fakes key on it
            else:
                w.write(dvar, struct.pack("<I", dvar))
        for wnd in p["windows"].values():
            lines, messages, text = wnd["base"], wnd["base"] + 0x1000, wnd["base"] + 0x2000
            w.write(wnd["at"], struct.pack("<IIIiiiiiiiiii", lines, messages, text, wnd["size"], wnd["lineCount"],
                                           wnd["padding"], 0, 0, wnd["fadeOut"], wnd["pos"], wnd["first"],
                                           wnd["active"], wnd["msgIndex"]))
            for i in range(wnd["lineCount"]):
                w.write(lines + 0x18 * i, struct.pack("<iiiiii", i % wnd["lineCount"], wnd["linePos"][i], 7, 1000,
                                                      0, wnd["lineFlags"][i]))
                w.write(messages + 8 * i, struct.pack("<ii", *wnd["msgTimes"][i]))
            w.write(text, b"t" * wnd["size"])
        w.write(TEMP_LINE, (p["texts"] * 3).encode()[:512].ljust(512, b"."))
        w.write(LINE_OFFSET_FIELD, struct.pack("<I", p["lineOffset"]))
        w.write(CLIENTS_PTR, struct.pack("<I", CLIENT_ACTIVE))
        w.write(MAX_LOCAL, struct.pack("<i", 1))
        w.write(CLIENT_ACTIVE + 0x2AA4, struct.pack("<i", p["serverTime"]))
        w.write(CON + VISIBLE, struct.pack("<i", 30))
        w.write(CON + DISPLAY_OFFSET, struct.pack("<i", p["displayOffset"]))
    return setup


def notify_inputs(n, seed, args):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        a = args(r)
        out.append({"args": a, "setup": notify_state(r)})
    return out


def any_window(r):
    return WINDOWS[r.choice(list(WINDOWS))]


CASES += [
    {"name": "Con_GetDefaultMsgDuration", "ret": "int", "builds": SERVER, "fakes": NOTIFY_FAKES,
     "observe": NOTIFY_SEEN, "inputs": notify_inputs(60, 743, lambda r: [r.choice([1, 2, 3, 4, 5, 6])])},
    {"name": "Con_UpdateMessage", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES, "observe": NOTIFY_SEEN,
     "inputs": notify_inputs(150, 762, lambda r: [0, any_window(r), r.choice([0, 3000, -5])])},
    {"name": "Con_CopyCurrentConsoleLineText", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES,
     "observe": NOTIFY_SEEN, "inputs": notify_inputs(300, 834, lambda r: [any_window(r), OBJECTS + 0x60000])},
    {"name": "Con_UpdateMessageWindowLine", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES,
     "observe": NOTIFY_SEEN, "inputs": notify_inputs(400, 1014, lambda r: [0, any_window(r), r.choice([0, 1]),
                                                                          r.choice([0, 1, 3])])},
    {"name": "Con_UpdateNotifyMessage", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES,
     "observe": NOTIFY_SEEN, "inputs": notify_inputs(200, 1115, lambda r: [0, r.choice([0, 2, 7]),
                                                                          r.choice([0, 2500, -10]),
                                                                          r.choice([0, 1])])},
    {"name": "Con_UpdateNotifyLine", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES, "observe": NOTIFY_SEEN,
     "inputs": notify_inputs(200, 1140, lambda r: [0, r.choice([0, 2, 7]), r.choice([0, 1]), r.choice([0, 1])])},
]


# --- HUD timing: lines culled when their message ends, a message's opacity (fading out, fading in, scrolling into
# place), and the typewriter clicks (the print speed is never 0 here: the original then divides by zero, B0084).
SOUNDS_ON = 0x079EF0C8
H = {}
HUD_FAKES = dict(NOTIFY_FAKES, **{"Dvar_GetBool": lambda mu: H["sounds"], "SND_Play": lambda mu: None})
HUD_SEEN = dict(NOTIFY_SEEN, **{"SND_Play": "sifixxb", "Dvar_GetBool": "i"})
MESSAGE_SLOT = OBJECTS + 0x61000


def hud_inputs(n, seed, args):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        base = notify_state(r)
        q = {"sounds": r.choice([0, 1]), "start": r.choice([0, 1000, 99000, 100500]),
             "end": r.choice([0, 1000, 99900, 100100, 105000]), "fadeIn": r.choice([0, 100, 400]),
             "fadeOut": r.choice([1, 300, 1000]), "scroll": r.choice([0, 200, 600]),
             "typing": r.choice([90000, 99990, 100000, 100100]), "lastSound": r.choice([0, 99000, 99950, 100000]),
             "speed": r.choice([30, 50, 1])}
        a = args(r)

        def setup(w, base=base, q=q):
            base(w)
            H.clear()
            H.update(q)
            N["ints"][PRINT_SPEED] = q["speed"]
            T["ints"][PRINT_SPEED] = q["speed"]
            w.write(MESSAGE_SLOT, struct.pack("<ii", q["start"], q["end"]))
            w.write(WINDOWS["minicon"] + 0x18, struct.pack("<iii", q["scroll"], q["fadeIn"], q["fadeOut"]))
            w.write(WINDOW_DATA + 0x8000 + 0xC, struct.pack("<ii", q["typing"], q["lastSound"]))
            w.write(CLIENT_ACTIVE + 0x2AA4, struct.pack("<i", 100000))
        out.append({"args": a, "setup": setup})
    return out


def float_bits(f):
    return struct.unpack("<I", struct.pack("<f", f))[0]


CASES += [
    {"name": "Con_CullFinishedLines", "ret": "void", "builds": SERVER, "fakes": HUD_FAKES, "observe": HUD_SEEN,
     "inputs": hud_inputs(300, 2778, lambda r: [r.choice([0, 5000, 100000, 200000]), any_window(r)])},
    {"name": "Con_GetMessageAlpha", "ret": "float", "builds": SERVER, "fakes": HUD_FAKES, "observe": HUD_SEEN,
     "inputs": hud_inputs(500, 2805, lambda r: [MESSAGE_SLOT, WINDOWS["minicon"],
                                                r.choice([0, 1000, 99000, 99800, 100000, 100050, 104900]),
                                                r.choice([0, 1])])},
    {"name": "TypewriterSounds", "ret": "void", "builds": SERVER, "fakes": HUD_FAKES, "observe": HUD_SEEN,
     "inputs": hud_inputs(400, 2629, lambda r: [0, WINDOWS["console"], WINDOW_DATA + 0x8000])},
]


# --- One HUD line: every alignment, the HUD font for typewriter lines, plain/subtitle/typewriter/pulse drawing and the
# pulse's glow by line kind. ScrPlace_ApplyRect is faked as an affine map so the placement shows in the draws.
LINE_LOG = OBJECTS + 0x70000
HUD_FONT, LINE_FONT, SCR_PLACE, LINE_COLOR = 0x00C0E000, OBJECTS + 0x6F000, OBJECTS + 0x6F100, OBJECTS + 0x6F200
COLOR_BASE, GLOW_CHECKPOINT, GLOW_COMPLETED, GLOW_FAILED, GLOW_UPDATED = (0x012187A4, 0x079EF150, 0x079EF424,
                                                                         0x079EF3F8, 0x0798740C)
CG_MEDIA_DECODE = 0x011AC558 + 0x16A4
L = {}


def f32(mu, i):
    return struct.unpack("<f", struct.pack("<I", arg(mu, i)))[0]


def log_line(mu, tag, ints, colors):
    """A draw: its tag, the four floats (x, y, xScale, yScale at args 5-8), the given int args, the colours' values."""
    m = machine()
    n = struct.unpack("<I", bytes(mu.mem_read(LINE_LOG, 4)))[0]
    entry = struct.pack("<I", tag) + b"".join(struct.pack("<I", arg(mu, i)) for i in [5, 6, 7, 8] + ints)
    entry += b"".join(bytes(mu.mem_read(arg(mu, i), 16)) for i in colors)
    m.program_write(LINE_LOG + 4 + n * 128, entry.ljust(128, b"\0"))
    m.program_write(LINE_LOG, struct.pack("<I", n + 1))


def apply_rect(mu):
    for i, (mul, add) in enumerate([(2.0, arg(mu, 5)), (1.5, arg(mu, 6)), (1.25, 0), (0.75, 0)]):
        p = arg(mu, 1 + i)
        v = struct.unpack("<f", bytes(mu.mem_read(p, 4)))[0]
        mu.mem_write(p, struct.pack("<f", v * mul + add))


LINE_FAKES = dict(HUD_FAKES, **{
    "UI_GetFontHandle": lambda mu: HUD_FONT,
    "R_NormalizedTextScale": lambda mu: f32(mu, 1) * (0.5 if arg(mu, 0) == HUD_FONT else 0.75),
    "R_ConsoleTextWidth": lambda mu: L["width"] + arg(mu, 3) + (arg(mu, 4) & 0xF),
    "R_TextHeight": lambda mu: 21 if arg(mu, 0) == HUD_FONT else L["height"],
    "ScrPlace_ApplyRect": apply_rect,
    "Dvar_GetVec3": lambda mu: mu.mem_write(arg(mu, 1), struct.pack("<3f", *L["colors"][arg(mu, 0)][:3])),
    "Dvar_GetVec4": lambda mu: mu.mem_write(arg(mu, 1), struct.pack("<4f", *L["colors"][arg(mu, 0)])),
    "R_AddCmdDrawConsoleTextInternal": lambda mu: log_line(mu, 1, [0, 1, 2, 3, 4, 10], [9]),
    "R_AddCmdDrawConsoleTextSubtitleInternal": lambda mu: log_line(mu, 2, [0, 1, 2, 3, 4, 10], [9, 11]),
    "R_AddCmdDrawConsoleTextTypewriterFXInternal": lambda mu: log_line(mu, 3, [0, 1, 2, 3, 4, 10, 11, 12, 13, 14],
                                                                       [9]),
    "R_AddCmdDrawConsoleTextPulseFXInternal": lambda mu: log_line(mu, 4, [1, 2, 3, 4, 10, 12, 13, 14, 15, 16, 17],
                                                                  [9, 11])})
LINE_SEEN = dict(HUD_SEEN, **{"UI_GetFontHandle": "iif", "R_NormalizedTextScale": "if", "R_ConsoleTextWidth": "iiiii",
                              "R_TextHeight": "i", "Dvar_GetVec3": "ix", "Dvar_GetVec4": "ix"})
LINE_FLAGS = [0, 0x20, 0x21, 1, 0x41, 0x51, 0x45, 0x49, 0x4D, 0x5D, 0x61, 0x40, 0x10, 0x31]


def line_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        base = notify_state(r)
        q = {"width": r.choice([0, 40, 333]), "height": r.choice([12, 16, 30]), "flags": r.choice(LINE_FLAGS),
             "typing": r.choice([0, 5000, 99999, 100000, 100001, 200000]), "sounds": r.choice([0, 1]),
             "colors": {d: tuple(r.choice([0.0, 0.25, 0.5, 1.0]) for _ in range(4))
                        for d in (COLOR_BASE, GLOW_CHECKPOINT, GLOW_COMPLETED, GLOW_FAILED, GLOW_UPDATED)},
             "color": tuple(r.choice([0.0, 0.3, 1.0]) for _ in range(4))}
        name = r.choice(["console", "minicon", "error", "game0", "game3"])
        line = r.randint(0, 3)
        a = [0, SCR_PLACE, r.choice([0, 10, -7, 320]), r.choice([0, 12, 470]), r.choice([0, 10, 48]),
             r.choice([0, 1, 4]), r.choice([0, 2, 5]), LINE_FONT, WINDOWS[name], line, LINE_COLOR,
             r.choice([0, 3, 128]), float_bits(r.choice([1.0, 0.5, 1.75])), r.randint(0, 15)]

        def setup(w, base=base, q=q, name=name, line=line):
            base(w)
            L.clear()
            L.update(q)
            H.clear()
            H.update(sounds=q["sounds"])
            N["ints"][PRINT_SPEED] = 30
            T["ints"][PRINT_SPEED] = 30
            for d in q["colors"]:
                w.write(d, struct.pack("<I", d))  # each dvar pointer names itself for the colour fakes
            w.write(CG_MEDIA_DECODE, struct.pack("<II", 0x0BADF00D, 0x0BADBEEF))
            w.write(LINE_COLOR, struct.pack("<4f", *q["color"]))
            wnd = N["windows"][name]
            w.write(wnd["base"] + 0x18 * line + 0xC, struct.pack("<iii", q["typing"], 0, q["flags"]))
            w.write(CLIENT_ACTIVE + 0x2AA4, struct.pack("<i", 100000))
            w.write(LINE_LOG, b"\0" * 4)
        out.append({"args": a, "setup": setup})
    return out


CASES += [
    {"name": "Con_DrawMessageLineOnHUD", "ret": "void", "builds": SERVER, "fakes": LINE_FAKES, "observe": LINE_SEEN,
     "inputs": line_inputs(600, 2680)},
]


# --- A window's lines drawn newest first or oldest first: messages starting, scrolling into place, fading and ending
# around the server time, up or down, in demos too (messages more than a second ahead are skipped there).
WINDOW_DRAW_FAKES = dict(LINE_FAKES, **{"Demo_IsPlaying": lambda mu: L["demo"],
                                        "ScrPlace_GetView": lambda mu: SCR_PLACE})
WINDOW_DRAW_SEEN = dict(LINE_SEEN, **{"Demo_IsPlaying": "", "ScrPlace_GetView": "i"})


def window_draw_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        base = notify_state(r)
        name = r.choice(["minicon", "error", "game0", "game2"])
        q = {"width": r.choice([0, 40]), "height": r.choice([12, 16]), "sounds": 0, "demo": r.choice([0, 0, 1]),
             "colors": {}, "scroll": r.choice([0, 250, 1000, -100]), "fadeIn": r.choice([0, 100, 400]),
             "fadeOut": r.choice([1, 300, 1000]),
             "times": [(r.choice([94000, 99000, 99800, 99950, 100000, 100900, 101500]),
                        r.choice([99000, 99999, 100000, 100100, 100600, 103000])) for _ in range(100)],
             "flags": [r.choice([0, 0x20, 1]) for _ in range(100)]}
        a = [0, WINDOWS[name], r.choice([0, 8, 320]), r.choice([0, 100, 470]), r.choice([0, 10, 16]),
             r.choice([0, 1]), r.choice([0, 2]), r.choice([0, 1]), LINE_FONT, LINE_COLOR, r.choice([0, 3]),
             float_bits(r.choice([1.0, 0.75])), r.choice([0, 1, 6])]
        color = tuple(r.choice([0.25, 1.0]) for _ in range(4))

        def setup(w, base=base, q=q, name=name, color=color):
            base(w)
            L.clear()
            L.update(q)
            H.clear()
            H.update(sounds=0)
            wnd = N["windows"][name]
            w.write(wnd["at"] + 0x18, struct.pack("<iii", q["scroll"], q["fadeIn"], q["fadeOut"]))
            for i in range(wnd["lineCount"]):
                w.write(wnd["base"] + 0x1000 + 8 * i, struct.pack("<ii", *q["times"][i]))
                w.write(wnd["base"] + 0x18 * i + 0x14, struct.pack("<i", q["flags"][i]))
            w.write(LINE_COLOR, struct.pack("<4f", *color))
            w.write(CLIENT_ACTIVE + 0x2AA4, struct.pack("<i", 100000))
            w.write(LINE_LOG, b"\0" * 4)
        out.append({"args": a, "setup": setup})
    return out


CASES += [
    {"name": "Con_DrawMessageWindowNewToOld", "ret": "void", "builds": SERVER, "fakes": WINDOW_DRAW_FAKES,
     "observe": WINDOW_DRAW_SEEN, "inputs": window_draw_inputs(500, 2852)},
    {"name": "Con_DrawMessageWindowOldToNew", "ret": "void", "builds": SERVER, "fakes": WINDOW_DRAW_FAKES,
     "observe": WINDOW_DRAW_SEEN, "inputs": window_draw_inputs(500, 2935)},
]


# --- A window drawn by mode (and an unhandled mode's assert), shown or not by the HUD and intermission.
MSGWND_FAKES = dict(WINDOW_DRAW_FAKES, **{"CL_ShouldDisplayHud": lambda mu: L["hud"]})
MSGWND_SEEN = dict(WINDOW_DRAW_SEEN, **{"CL_ShouldDisplayHud": "i"})


def msgwnd_inputs(n, seed):
    out = []
    for case in window_draw_inputs(n, seed):
        r = random.Random(seed + len(out))
        a = case["args"]
        q = {"hud": r.choice([0, 1, 1]), "pm": r.choice([0, 6, 6, 5])}
        # Con_DrawMessageWindow(lc, msgwnd, x, y, charHeight, horz, vert, font, color, style, scale, mode, align)
        args = a[:7] + a[8:12] + [r.choice([0, 1, 2, 3, 4, -1])] + a[12:]

        def setup(w, base=case["setup"], q=q):
            base(w)
            L.update(hud=q["hud"])
            w.write(CLIENT_ACTIVE + 0x74, struct.pack("<i", q["pm"]))
        out.append({"args": args, "setup": setup})
    return out


CASES += [
    {"name": "Con_DrawMessageWindow", "ret": "void", "builds": SERVER, "fakes": MSGWND_FAKES, "observe": MSGWND_SEEN,
     "inputs": msgwnd_inputs(400, 3030)},
]


# --- The game message windows (paused or not, every index, font scales), the mini console (its line count changing
# clears it; out of range fires the assert) and the errors.
CG_PAUSED, MINICON_LINES = 0x011AE314, 0x079EF3EC


def hud_window_inputs(n, seed, args):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        base = notify_state(r)
        q = {"width": 40, "height": 16, "sounds": 0, "demo": 0, "colors": {}, "hud": r.choice([0, 1, 1]),
             "pm": r.choice([0, 6]), "paused": r.choice([0, 0, 1]), "lines": r.choice([4, 12, 100, 5, 0, 101, -1]),
             "scroll": r.choice([0, 250]), "fadeIn": r.choice([0, 100]), "fadeOut": r.choice([1, 300]),
             "times": [(r.choice([99000, 99950, 100000, 100900]), r.choice([99999, 100100, 103000]))
                       for _ in range(100)]}
        a = args(r)

        def setup(w, base=base, q=q):
            base(w)
            L.clear()
            L.update(q)
            H.clear()
            H.update(sounds=0)
            for d, v in ((CG_PAUSED, q["paused"]), (MINICON_LINES, q["lines"])):
                w.write(d, struct.pack("<I", d))
                N["ints"][d] = v
            for wnd in N["windows"].values():
                w.write(wnd["at"] + 0x18, struct.pack("<iii", q["scroll"], q["fadeIn"], q["fadeOut"]))
                for i in range(wnd["lineCount"]):
                    w.write(wnd["base"] + 0x1000 + 8 * i, struct.pack("<ii", *q["times"][i]))
            w.write(LINE_COLOR, struct.pack("<4f", 1.0, 0.5, 0.25, 0.75))
            w.write(CLIENT_ACTIVE + 0x2AA4, struct.pack("<i", 100000))
            w.write(CLIENT_ACTIVE + 0x74, struct.pack("<i", q["pm"]))
            w.write(LINE_LOG, b"\0" * 4)
        out.append({"args": a, "setup": setup})
    return out


ALPHAS = [1.0, 0.5, 0.0]
CASES += [
    {"name": "Con_DrawGameMessageWindow", "ret": "void", "builds": SERVER, "fakes": MSGWND_FAKES,
     "observe": MSGWND_SEEN,
     "inputs": hud_window_inputs(300, 3059, lambda r: [0, r.choice([0, 1, 2, 3, 4]), r.choice([0, 20]),
                                                       r.choice([0, 300]), r.choice([0, 1]), r.choice([0, 2]),
                                                       LINE_FONT, float_bits(r.choice([0.25, 0.3, 1.0])),
                                                       LINE_COLOR, r.choice([0, 3]), r.choice([0, 5]),
                                                       r.choice([0, 1, 2, 3])])},
    {"name": "Con_DrawMiniConsole", "ret": "void", "builds": SERVER, "fakes": MSGWND_FAKES, "observe": MSGWND_SEEN,
     "inputs": hud_window_inputs(200, 3084, lambda r: [0, r.choice([0, 8]), r.choice([0, 40]),
                                                       float_bits(r.choice(ALPHAS))])},
    {"name": "Con_DrawErrors", "ret": "void", "builds": SERVER, "fakes": MSGWND_FAKES, "observe": MSGWND_SEEN,
     "inputs": hud_window_inputs(200, 3118, lambda r: [0, r.choice([0, 8]), r.choice([0, 40]),
                                                       float_bits(r.choice(ALPHAS))])},
    {"name": "Con_IsValidGameMessageWindow", "ret": "bool", "builds": SERVER,
     "inputs": [{"args": [i]} for i in (-1, 0, 1, 3, 4, 0x7FFFFFFF)]},
    {"name": "Con_IsGameMessageWindowActive", "ret": "bool", "builds": SERVER, "fakes": NOTIFY_FAKES,
     "observe": NOTIFY_SEEN, "inputs": notify_inputs(100, 3137, lambda r: [0, r.choice([0, 1, 2, 3, 4])])},
]


# --- The chat prompt: only while the message catcher is on; "Say"/"Say Team" by the chat's team flag, at the chat
# field's height, and the field drawn after the prompt.
PLAYER_KEYS = 0x0122E328
SAY_LOG = OBJECTS + 0x78000


def log_say(mu, tag, ints, text_arg=None, color_arg=None):
    m = machine()
    n = struct.unpack("<I", bytes(mu.mem_read(SAY_LOG, 4)))[0]
    entry = struct.pack("<I", tag) + b"".join(struct.pack("<I", arg(mu, i)) for i in ints)
    if text_arg is not None:
        entry += bytes(mu.mem_read(arg(mu, text_arg), 32)).split(b"\0")[0].ljust(32, b"\0")
    if color_arg is not None:
        entry += bytes(mu.mem_read(arg(mu, color_arg), 16))
    m.program_write(SAY_LOG + 4 + n * 128, entry.ljust(128, b"\0"))
    m.program_write(SAY_LOG, struct.pack("<I", n + 1))


SAY_FAKES = {
    "Sys_GetValue": lambda mu: SCRATCH + 0x80000 + 0x10000 * arg(mu, 0),
    "SEH_SafeTranslateString": lambda mu: STRINGS + (0x40 if bytes(mu.mem_read(arg(mu, 0), 11)) == b"EXE_SAYTEAM"
                                                     else 0),
    "UI_GetFontHandle": lambda mu: LINE_FONT + (arg(mu, 1) << 4),
    "R_NormalizedTextScale": lambda mu: f32(mu, 1) * 0.75,
    "R_TextHeight": lambda mu: L["height"],
    "R_TextWidth": lambda mu: L["width"],
    "CL_DrawText": lambda mu: log_say(mu, 1, [0, 2, 3, 4, 5, 6, 7, 8, 9, 11], 1, 10),
    "Field_Draw": lambda mu: log_say(mu, 2, [0, 1, 2, 3, 4, 5, 6])}
SAY_SEEN = {"Sys_GetValue": "i", "SEH_SafeTranslateString": "s", "UI_GetFontHandle": "iif",
            "R_NormalizedTextScale": "if", "R_TextHeight": "i", "R_TextWidth": "isii"}


def say_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        q = {"catcher": r.choice([0, 0x20, 0x21, 1, 0x28]), "team": r.choice([0, 1, 7]),
             "charHeight": r.choice([16.0, 12.0, 48.0, 0.0, 10.5]), "height": r.choice([0, 16, 21]),
             "width": r.choice([0, 37, 120])}

        def setup(w, q=q):
            L.clear()
            L.update(q)
            w.write(CLIENT_UI + 4, struct.pack("<i", q["catcher"]))
            w.write(PLAYER_KEYS + 0x10, struct.pack("<f", q["charHeight"]))
            w.write(PLAYER_KEYS + 0x118, struct.pack("<i", q["team"]))
            w.write(STRINGS, b"Say\0")
            w.write(STRINGS + 0x40, b"Say Team\0")
            w.write(SAY_LOG, b"\0" * 4)
        out.append({"args": [0, r.choice([0, 8, 100]), r.choice([0, 30, 400])], "setup": setup})
    return out


CASES += [
    {"name": "Con_DrawSay", "ret": "void", "builds": SERVER, "fakes": SAY_FAKES, "observe": SAY_SEEN,
     "inputs": say_inputs(200, 3150)},
]


# --- Time jumps and nudges: every window's messages restart or move (lines sharing a message move it once), clamped
# to start between 0 and a second from now.
def times_inputs(n, seed, args):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        base = notify_state(r)
        shared = r.choice([0, 1, 2])
        times = [(r.choice([0, 50, 1000, 99500, 100000, 100900, 102000]), r.choice([0, 500, 100500, 104000]))
                 for _ in range(100)]
        a = args(r)

        def setup(w, base=base, shared=shared, times=times):
            base(w)
            for wnd in N["windows"].values():
                for i in range(wnd["lineCount"]):
                    index = i // shared if shared else i
                    w.write(wnd["base"] + 0x18 * i, struct.pack("<i", index % wnd["lineCount"]))
                    w.write(wnd["base"] + 0x1000 + 8 * i, struct.pack("<ii", *times[i]))
            w.write(CLIENT_ACTIVE + 0x2AA4, struct.pack("<i", 100000))
        out.append({"args": a, "setup": setup})
    return out


NUDGES = [0, 30, -30, 2000, -150000, 7]
CASES += [
    {"name": "Con_ResetMessageWindowTimes", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES,
     "observe": NOTIFY_SEEN, "inputs": times_inputs(200, 418, lambda r: [any_window(r), r.choice([0, 5000, 100000])])},
    {"name": "Con_TimeJumped", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES, "observe": NOTIFY_SEEN,
     "inputs": times_inputs(150, 449, lambda r: [0, r.choice([0, 5000, 100000])])},
    {"name": "Con_NudgeMessageWindowTimes", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES,
     "observe": NOTIFY_SEEN, "inputs": times_inputs(300, 462, lambda r: [any_window(r), r.choice(NUDGES),
                                                                         r.choice([0, 100000, 98000])])},
    {"name": "Con_TimeNudged", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES, "observe": NOTIFY_SEEN,
     "inputs": times_inputs(150, 509, lambda r: [0, r.choice(NUDGES)])},
]


# --- Setting the windows up: one window over given storage (lineCount under padding and fadeOut 0 fire the asserts),
# the whole message buffer from its dvars (times rounded to milliseconds), and the client assets (Con_CheckResize).
LINE_COUNTS, SCROLL_TIMES, FADE_INS, FADE_OUTS = 0x01218610, 0x01218C20, 0x0122D91C, 0x01218794


def init_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        base = notify_state(r)
        ints = {MINICON_LINES: r.choice([4, 100, 0])}
        floats = {}
        for i in range(4):
            ints[LINE_COUNTS + 4 * i] = r.choice([0, 4, 9])
            for table in (SCROLL_TIMES, FADE_INS, FADE_OUTS):
                floats[table + 4 * i] = r.choice([0.0, 0.25, 1.0, 0.0005, 2.4999, 0.1])

        def setup(w, base=base, ints=ints, floats=floats):
            base(w)
            for d in list(ints) + list(floats):
                w.write(d, struct.pack("<I", d))  # each slot points at itself: the fakes key on it
            N["ints"].update(ints)
            N["floats"].update(floats)
        out.append({"args": [], "setup": setup})
    return out


def window_init_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        a = [OBJECTS + 0x6E000, OBJECTS + 0x6E100, OBJECTS + 0x6E200, OBJECTS + 0x6E300, r.choice([0, 3, 12, 100]),
             r.choice([0, 3, 5]), r.choice([0, 1024, 4096]), r.choice([0, 250, -1]), r.choice([0, 1, 300]),
             r.choice([1, 0, 500, -2])]
        out.append({"args": a, "setup": lambda w: w.write(OBJECTS + 0x6E000, b"\xCC" * 0x34)})
    return out


CASES += [
    {"name": "Con_InitMessageWindow", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES, "observe": NOTIFY_SEEN,
     "inputs": window_init_inputs(200, 598)},
    {"name": "Con_InitMessageBuffer", "ret": "void", "builds": SERVER, "fakes": NOTIFY_FAKES, "observe": NOTIFY_SEEN,
     "inputs": init_inputs(150, 1165)},
    {"name": "Con_InitClientAssets", "ret": "void", "builds": SERVER, "fakes": DRAW_FAKES, "observe": DRAW_SEEN,
     "inputs": draw_inputs(100, 732)},
]


# --- The chat line's setup (not in demos; the screen height picks the font size) and its two commands; "\echo"
# typed into a freshly opened console; and copying the console output out (wrapped or not, cut to the newest
# maxSize - 1 characters).
def screen_dimensions(mu):
    mu.mem_write(arg(mu, 0), struct.pack("<i", 1280))
    mu.mem_write(arg(mu, 1), struct.pack("<i", L["height"]))
    mu.mem_write(arg(mu, 2), struct.pack("<f", 1.7777778))


CHAT_FAKES = {"Demo_IsPlaying": lambda mu: L["demo"], "CL_GetScreenDimensions": screen_dimensions,
              "Con_ToggleConsole": lambda mu: None, "Field_AdjustScroll": lambda mu: None}
CHAT_SEEN = {"Demo_IsPlaying": "", "CL_GetScreenDimensions": "xxxi", "Con_ToggleConsole": "",
             "Field_AdjustScroll": "iii"}


def chat_inputs(n, seed, args):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        q = {"demo": r.choice([0, 0, 1]), "height": r.choice([480, 768, 769, 1080]),
             "catcher": r.choice([0, 0x20, 0x21, 8])}

        def setup(w, q=q):
            L.clear()
            L.update(q)
            w.write(CLIENT_UI + 4, struct.pack("<i", q["catcher"]))
            w.write(PLAYER_KEYS, b"\x5A" * 0x120)
            w.write(CONSOLE_FIELD, field_bytes("map mp_raid"))
        out.append({"args": args(r), "setup": setup})
    return out


def copy_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        size = r.choice([64, 200])
        p = {"active": r.choice([0, 1, 3]), "size": size, "end": r.randint(0, size - 1),
             "begin": r.randint(0, size - 1), "first": r.randint(0, 3)}
        text = bytes(r.randint(0x41, 0x5A) for _ in range(size))

        def setup(w, p=p, text=text):
            lines, buf = OBJECTS + 0x6D000, OBJECTS + 0x6D400
            w.write(lines + 0x18 * p["first"] + 4, struct.pack("<i", p["begin"]))
            w.write(buf, text)
            w.write(CON + 4, struct.pack("<IIIi", lines, 0, buf, p["size"]))
            w.write(CON + 4 + 0x24, struct.pack("<iii", p["end"], p["first"], p["active"]))
            w.write(OBJECTS + 0x6D800, b"\xCC" * 256)
        out.append({"args": [OBJECTS + 0x6D800, r.choice([1, 2, 16, 64, 256])], "setup": setup})
    return out


CASES += [
    {"name": "SetupChatField", "ret": "void", "builds": SERVER, "fakes": CHAT_FAKES, "observe": CHAT_SEEN,
     "inputs": chat_inputs(100, 269, lambda r: [0, r.choice([0, 1, 2]), r.choice([0, 543, 588])])},
    {"name": "Con_ChatModePublic_f", "ret": "void", "builds": SERVER, "fakes": CHAT_FAKES, "observe": CHAT_SEEN,
     "inputs": chat_inputs(30, 298, lambda r: [])},
    {"name": "Con_ChatModeTeam_f", "ret": "void", "builds": SERVER, "fakes": CHAT_FAKES, "observe": CHAT_SEEN,
     "inputs": chat_inputs(30, 314, lambda r: [])},
    {"name": "Con_Echo_f", "ret": "void", "builds": SERVER, "fakes": CHAT_FAKES, "observe": CHAT_SEEN,
     "inputs": chat_inputs(10, 370, lambda r: [])},
    {"name": "Con_GetTextCopy", "ret": "void", "builds": SERVER, "inputs": copy_inputs(400, 379)},
]


# --- Building messages: a character, a string and an inline icon (sizes rounded and clamped, flipped or not, names
# of any length), with the length asserts reached by messages already at their limit.
MSG, MATERIAL, MATERIAL_NAME = OBJECTS + 0x6C000, OBJECTS + 0x6C800, OBJECTS + 0x6C900
ICON_NAMES = ["killiconheadshot", "", "x", "hud_icon_" + "m" * 40, "y" * 300]
MESSAGE_FAKES = {"IsValidMaterialHandle": lambda mu: L["valid"], "Assert_MyHandler": lambda mu: 1,
                 "Sys_GetValue": lambda mu: SCRATCH + 0x80000 + 0x10000 * arg(mu, 0)}
MESSAGE_SEEN = {"IsValidMaterialHandle": "q", "Assert_MyHandler": "siiss"}


def message_inputs(n, seed, args):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        q = {"valid": r.choice([1, 1, 0]), "name": r.choice(ICON_NAMES)}

        def setup(w, q=q):
            L.clear()
            L.update(q)
            w.write(MSG, b"\xCC" * 0x400)
            w.write(MATERIAL, struct.pack("<I", MATERIAL_NAME))
            w.write(MATERIAL_NAME, q["name"].encode() + b"\0")
            w.write(STRINGS, b"^1Player^7 killed \0")
        out.append({"args": args(r), "setup": setup})
    return out


CASES += [
    {"name": "CL_AddMessageChar", "ret": "int", "builds": SERVER, "fakes": MESSAGE_FAKES, "observe": MESSAGE_SEEN,
     "inputs": message_inputs(100, 1462, lambda r: [MSG, r.choice([0, 5, 99, 100]), r.choice([100, 0x400]),
                                                   r.choice([0x41, 0, 0x5E, 0xFF])])},
    {"name": "CL_AddMessageString", "ret": "int", "builds": SERVER, "fakes": MESSAGE_FAKES, "observe": MESSAGE_SEEN,
     "inputs": message_inputs(100, 1472, lambda r: [MSG, r.choice([0, 5, 90, 100]), r.choice([100, 0x400]),
                                                   r.choice([STRINGS, STRINGS + 18, STRINGS + 3])])},
    {"name": "CL_AddMessageIcon", "ret": "int", "builds": SERVER, "fakes": MESSAGE_FAKES, "observe": MESSAGE_SEEN,
     "inputs": message_inputs(300, 1488, lambda r: [MSG, r.choice([0, 7, 95, 0x3F0]), r.choice([100, 0x400]),
                                                   MATERIAL, float_bits(r.choice([1.0, 0.5, 0.25, 4.0, 0.0, 1.4999,
                                                                                  0.51])),
                                                   float_bits(r.choice([1.0, 2.0, 0.0, 5.0, 0.3])),
                                                   r.choice([0, 1])])},
]


# --- A revive line (icon, text and newline into the obituary window, at the dvar's width or the console's), and the
# pulse text's sounds over the typing and decay times (a letter time of 0 fires the assert and divides by zero in
# both, so it isn't given).
DEATH_WIDTH = 0x012188CC
REVIVE_FAKES = dict(MESSAGE_FAKES, **{"Dvar_GetInt": lambda mu: L["width"], "CL_ConsolePrint": lambda mu: None})
REVIVE_SEEN = dict(MESSAGE_SEEN, **{"Dvar_GetInt": "i", "CL_ConsolePrint": "iisiii"})


def revive_inputs(n, seed):
    out = []
    r = random.Random(seed)
    for case in message_inputs(n, seed, lambda r: []):
        q = {"width": r.choice([0, 300]), "visible": r.choice([0, 512]), "dvar": r.choice([DEATH_WIDTH, DEATH_WIDTH, 0])}
        text = r.choice([STRINGS, STRINGS + 18])

        def setup(w, base=case["setup"], q=q):
            base(w)
            L.update(width=q["width"], name=L["name"][:40])
            w.write(MATERIAL_NAME, L["name"].encode() + b"\0")
            w.write(DEATH_WIDTH, struct.pack("<I", q["dvar"]))
            w.write(CON + 0x10250, struct.pack("<i", q["visible"]))
        out.append({"args": [0, text, MATERIAL, float_bits(r.choice([1.0, 0.5, 2.0])),
                             float_bits(r.choice([1.0, 0.75])), r.choice([0, 1])], "setup": setup})
    return out


PULSE_FAKES = {"SND_Play": lambda mu: None, "Assert_MyHandler": lambda mu: 1}
PULSE_SEEN = {"SND_Play": "sifixxb", "Assert_MyHandler": "siiss"}


def pulse_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        keeper = r.choice([0, 1000, 1030, 1100, 1500, 3000, 900])

        def setup(w, keeper=keeper):
            w.write(OBJECTS + 0x6B000, struct.pack("<i", keeper))
        out.append({"args": [0, r.choice([900, 1000, 1029, 1030, 1061, 1450, 1700, 2600, 5000]),
                             r.choice([0, 1, 10, 40]), 1000, r.choice([30, 1, 50]), r.choice([0, 400, 1500]),
                             OBJECTS + 0x6B000], "setup": setup})
    return out


CASES += [
    {"name": "CL_ReviveMessagePrint", "ret": "void", "builds": SERVER, "fakes": REVIVE_FAKES, "observe": REVIVE_SEEN,
     "inputs": revive_inputs(150, 1521)},
    {"name": "CL_PlayTextFXPulseSounds", "ret": "void", "builds": SERVER, "fakes": PULSE_FAKES, "observe": PULSE_SEEN,
     "inputs": pulse_inputs(400, 3396)},
]


# --- A kill line: with or without an attacker (a suicide adds the localized text), every colour (and invalid ones,
# which fire the asserts), the console's pending line finished first, cl_noprint, and the console started on demand.
VICTIM, ATTACKER = STRINGS + 0x100, STRINGS + 0x140
DEATH_FAKES = dict(REVIVE_FAKES, **{"Dvar_GetBool": lambda mu: L["noprint"], "Con_OneTimeInit": lambda mu: None,
                                    "Con_UpdateNotifyLine": lambda mu: None,
                                    "UI_SafeTranslateString": lambda mu: STRINGS + 0x180})
DEATH_SEEN = dict(REVIVE_SEEN, **{"Dvar_GetBool": "i", "Con_OneTimeInit": "", "UI_SafeTranslateString": "s"})


def death_inputs(n, seed):
    out = []
    r = random.Random(seed)
    for case in revive_inputs(n, seed):
        q = {"noprint": r.choice([0, 0, 0, 1]), "init": r.choice([1, 1, 0]), "lineOffset": r.choice([0, 0, 12]),
             "display": r.choice([4, 5]), "active": r.choice([5, 6]),
             "attacker": r.choice(["", "Price", "^1x" * 30]), "victim": r.choice(["Soap", "", "v" * 60])}
        a = [0, ATTACKER, r.choice([0x31, 0x37, 0x5E, 0x2F, 0x3A]), VICTIM, r.choice([0x30, 0x39, 0x5E, 0x41]),
             MATERIAL, float_bits(r.choice([1.0, 0.5])), float_bits(1.0), r.choice([0, 1])]

        def setup(w, base=case["setup"], q=q):
            base(w)
            L.update(noprint=q["noprint"])
            w.write(ATTACKER, q["attacker"].encode() + b"\0")
            w.write(VICTIM, q["victim"].encode() + b"\0")
            w.write(STRINGS + 0x180, b"committed suicide\0")
            w.write(CON, struct.pack("<i", q["init"]))
            w.write(CON + 0x10238, struct.pack("<Ii", q["lineOffset"], q["display"]))
            w.write(CON + 4 + 0x2C, struct.pack("<i", q["active"]))
            w.write(NOPRINT, struct.pack("<I", NOPRINT))
        out.append({"args": a, "setup": setup})
    return out


CASES += [
    {"name": "CL_DeathMessagePrint", "ret": "void", "builds": SERVER, "fakes": DEATH_FAKES, "observe": DEATH_SEEN,
     "inputs": death_inputs(400, 1547)},
]


# --- The console's client setup: the dvar, the input line and history at the console's field size, the commands
# (by name and record; the functions' addresses differ between the builds) and the one-time init on demand.
INIT_FAKES = {"_Dvar_RegisterInt": lambda mu: 0x0D0D0D0D, "Cmd_AddCommandInternal": lambda mu: None,
              "Con_OneTimeInit": lambda mu: None, "Assert_MyHandler": lambda mu: 1}
INIT_SEEN = {"_Dvar_RegisterInt": "siiiis", "Cmd_AddCommandInternal": "sxi", "Con_OneTimeInit": "",
             "Assert_MyHandler": "siiss"}


def con_init_inputs(n, seed):
    r = random.Random(seed)
    out = []
    for _ in range(n):
        q = {"init": r.choice([0, 1]), "width": r.choice([588, 400]), "height": r.choice([16.0, 12.5])}

        def setup(w, q=q):
            w.write(CON, struct.pack("<i", q["init"]))
            w.write(0x00D97038, struct.pack("<if", q["width"], q["height"]))
            w.write(CONSOLE_FIELD, b"\x77" * 0x118)
            w.write(0x0122FC50, b"\x66" * 0x118 * 32)
        out.append({"args": [], "setup": setup})
    return out


CASES += [
    {"name": "Con_Init", "ret": "void", "builds": SERVER, "fakes": INIT_FAKES, "observe": INIT_SEEN,
     "inputs": con_init_inputs(6, 694)},
]


# --- The console's first use: every game window's dvars (names and descriptions written into their buffers, each
# registration returning its name's address so the stored dvars show which went where), the typewriter colour, the
# console window and the rest.
ONE_TIME_FAKES = {"_Dvar_RegisterFloat": lambda mu: arg(mu, 0), "_Dvar_RegisterInt": lambda mu: arg(mu, 0),
                  "_Dvar_RegisterVec3": lambda mu: 0x0C0C0C0C, "Con_InitMessageBuffer": lambda mu: None,
                  "Con_CheckResize": lambda mu: None, "Assert_MyHandler": lambda mu: 1}
ONE_TIME_SEEN = {"_Dvar_RegisterFloat": "sfffis", "_Dvar_RegisterInt": "siiiis",
                 "_Dvar_RegisterVec3": "sfffffis", "Con_InitMessageBuffer": "", "Con_CheckResize": "",
                 "Assert_MyHandler": "siiss"}

CASES += [
    {"name": "Con_OneTimeInit", "ret": "void", "builds": SERVER, "fakes": ONE_TIME_FAKES, "observe": ONE_TIME_SEEN,
     "inputs": [{"args": [], "setup": lambda w: w.write(CON, b"\xAB" * 0x40)}]},
]
