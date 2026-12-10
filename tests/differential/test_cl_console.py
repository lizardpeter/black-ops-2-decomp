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
