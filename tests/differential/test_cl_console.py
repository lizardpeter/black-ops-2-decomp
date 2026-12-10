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
