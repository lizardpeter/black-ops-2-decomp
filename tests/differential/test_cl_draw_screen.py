"""client_mp/cl_scrn_mp.cpp: CL_DrawScreen (server 00510050, Store MP 1401BC660).

The Store inlines CG_DrawChangelistMismatch, Con_DrawConsole and Con_DrawSolidConsole (all but the unfinished
line's part); the server calls them. So the leaves both reach are faked: the changelist warning's callees, the
corner print, the viewport and 2D projection, Con_CheckResize and Con_UpdateNotifyLine, and the server's other debug
draws. cg_draw2D (and the server's cg_drawVersion) are scratch bool or string dvars. In the Store the console's key
catcher and the unfinished line vary; on the server the catcher stays off (Con_DrawSolidConsole is the server's own,
tested in test_cl_console.py).
"""
import random
import struct

from harness import OBJECTS
from unicorn import x86_const as x86

S = {}
TEXT = OBJECTS + 0x1000
DVARS = OBJECTS + 0x2000
STRINGS = ("0", "1", "", "yes", "-3")
ADDR = {
    False: {"draw2D": 0x0111AC8C, "drawVersion": 0x07986DF8, "connstate": 0x01237058, "catchers": None,
            "font": 0x011AC9F8, "type": 0x10, "value": 0x18, "parties": (0x01316820, 0x01321A80),
            "inParty": 0x94F4, "host": 0xB228, "maxDiff": 0x0131624C, "changelist": 1511408},
    True: {"draw2D": 0x140E53A40, "drawVersion": None, "connstate": None, "catchers": 0x140E61794,
           "font": 0x140D771D0, "type": 0x18, "value": 0x20, "parties": (0x142D72DE0, 0x142D66F70),
           "inParty": 0xA094, "host": 0xBDDC, "maxDiff": 0x140E62940, "changelist": 0},
}
# the Store's con: lineOffset, displayLineOffset, prevChannel, consoleWindow.activeLineCount
CON = {"lineOffset": 0x143C23638, "displayLineOffset": 0x143C2363C, "prevChannel": 0x143C23640,
       "activeLineCount": 0x143C13430}


def arg(mu, i):
    if S["x64"]:
        return mu.reg_read((x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])
    return struct.unpack("<I", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_ESP) + 4 + 4 * i, 4)))[0]


def signed(v):
    v &= 0xFFFFFFFF
    return v - (1 << 32) if v & 0x80000000 else v


def va(mu):
    text = "c: %i s: %i" % (signed(arg(mu, 1)), signed(arg(mu, 2)))
    mu.mem_write(TEXT, text.encode() + b"\0")
    return TEXT


def vec2(mu):
    mu.mem_write(arg(mu, 1), struct.pack("<ff", 8.0, 0.0))


def crit(m, mu):
    m.observed.append(("critsect", arg(mu, 0)))
    if not S["x64"]:
        mu.reg_write(x86.UC_X86_REG_EAX, 0)


def end_event(m, mu):
    m.observed.append(("D3DPERF_EndEvent",))
    mu.reg_write(x86.UC_X86_REG_EAX, 0)


def setup(draw2d, version, connstate, catcher, line, verdicts, exit_paths, font, registered, limit, render):
    def run(w):
        x64 = w.m.x64
        a = ADDR[x64]
        S.update(x64=x64, exit=exit_paths, registered=registered, render=render)
        # each party's inParty and hostChangelist, and party_maxChangeListDiff (an int dvar of 50)
        for base, show in zip(a["parties"], verdicts):
            w.u32(base + a["inParty"], 1)
            w.u32(base + a["host"], 1000 if show else a["changelist"])
        # the server's Dvar_GetInt takes ints only (others print a warning); the Store's inlined read takes each type
        kind = limit if x64 else 6
        dvar = bytearray(0x60)
        struct.pack_into("<i", dvar, a["type"], kind or 0)
        if kind == 1:
            dvar[a["value"]] = 1
        elif kind == 2:
            struct.pack_into("<f", dvar, a["value"], 50.5)
        elif kind == 8:
            struct.pack_into("<Q", dvar, a["value"], w.cstr("50"))
        else:
            struct.pack_into("<i", dvar, a["value"], 50)
        w.write(DVARS + 0x200, bytes(dvar))
        w.ptr(a["maxDiff"], 0 if kind is None else DVARS + 0x200)
        for i, (key, (kind, value)) in enumerate((("draw2D", draw2d), ("drawVersion", version))):
            if a[key] is None:
                continue
            dvar = bytearray(0x60)
            struct.pack_into("<i", dvar, a["type"], 1 if kind == 0 else 8)  # DVAR_TYPE_BOOL, DVAR_TYPE_STRING
            if kind == 0:  # bool
                dvar[a["value"]] = value
            else:          # string
                ptr = w.cstr(STRINGS[value])
                struct.pack_into("<Q" if x64 else "<I", dvar, a["value"], ptr)
            w.write(DVARS + 0x100 * i, bytes(dvar))
            w.ptr(a[key], DVARS + 0x100 * i)
        w.ptr(a["font"], (0x00C00000 if not x64 else 0x140C00000) if font else 0)
        if x64:
            w.write(a["catchers"], bytes([catcher]))
            w.u32(CON["lineOffset"], line[0])
            w.u32(CON["displayLineOffset"], line[1])
            w.u32(CON["prevChannel"], line[2])
            w.u32(CON["activeLineCount"], line[3])
        else:
            w.u32(a["connstate"], connstate)
    return run


def inputs(seed):
    r = random.Random(seed)
    out = []
    for _ in range(200):
        out.append({"args": [r.choice((0, 0, 0, -1))], "setup": setup(
            (r.choice((0, 1)), r.choice((0, 1))) if r.random() < 0.7 else (7, r.randrange(len(STRINGS))),
            (0, r.choice((0, 1))) if r.random() < 0.7 else (7, r.randrange(len(STRINGS))),
            r.choice((10, 9, 0)), r.choice((0, 1, 3, 0x20)),
            (r.choice((0, 0, 5)), r.choice((3, 9, 10)), r.choice((0, 2)), r.choice((10, 11))),
            [r.random() < 0.5, r.random() < 0.5], r.random() < 0.15, r.random() < 0.8,
            r.choice((0, 0x00C00040)), r.choice((6, 6, 7, 1, 2, 8, None)), r.random() < 0.8)})
    return out


FAKES = {
    "G_ExitAfterConnectPaths": lambda mu: S["exit"],
    "R_RegisterFont": lambda mu: S["registered"] and S["registered"] | (0x140000000 if S["x64"] else 0),
    "CL_RegisterFont": lambda mu: S["registered"], "CG_GetCornerDebugPrintScale_X": lambda mu: 1.25,
    "R_TextWidth": lambda mu: 77, "Dvar_GetVec2": vec2,
    "va": va,
    "CG_CornerDebugPrint": lambda mu: 12.5, "store_1400D05C0": lambda mu: None,
    "R_AddCmdSetViewportValuesInternal": lambda mu: None, "R_AddCmdProjectionSet2DInternal": lambda mu: None,
    "Con_CheckResize": lambda mu: None, "Con_UpdateNotifyLine": lambda mu: None,
    "CL_SetFullScreenViewport": lambda mu: None, "CG_DrawFullScreenDebugOverlays": lambda mu: None,
    "CG_DrawUpperRightDebugInfo": lambda mu: None, "CG_DrawHostDebugInfo": lambda mu: None,
    "Demo_DrawProfile": lambda mu: None, "CG_DrawVersion": lambda mu: None, "DevGui_Draw": lambda mu: None,
    "Sys_IsRenderThread": lambda mu: S["render"],
    "Assert_MyHandler": lambda mu: 1,  # the server's assert that localClientNum is 0: ignored, the draw goes on
}
SEEN = {"G_ExitAfterConnectPaths": "", "R_RegisterFont": "si", "CL_RegisterFont": "si", "CG_GetCornerDebugPrintScale_X": "", "R_TextWidth": "xsiq",
        "va": "sii", "CG_CornerDebugPrint": "xxfffssqq",
        "store_1400D05C0": "i", "R_AddCmdSetViewportValuesInternal": "iiii", "R_AddCmdProjectionSet2DInternal": "",
        "Con_CheckResize": "", "Con_UpdateNotifyLine": "iib", "CL_SetFullScreenViewport": "",
        "CG_DrawFullScreenDebugOverlays": "i", "CG_DrawUpperRightDebugInfo": "i", "CG_DrawHostDebugInfo": "i",
        "Demo_DrawProfile": "", "CG_DrawVersion": "i", "DevGui_Draw": "i", "Assert_MyHandler": "sixss"}
def begin_event(m, mu):
    m.observed.append(("D3DPERF_BeginEvent",))
    mu.reg_write(x86.UC_X86_REG_EAX, 0)


def wide(m, mu):
    m.observed.append(("MultiByteToWideChar",))
    mu.reg_write(x86.UC_X86_REG_EAX, 0)


IMPORTS = {"d3d9.dll!D3DPERF_BeginEvent": (begin_event, 2), "kernel32.dll!MultiByteToWideChar": (wide, 6),
           "kernel32.dll!OutputDebugStringA": (lambda m, mu: m.observed.append(("OutputDebugStringA",)), 1),"kernel32.dll!EnterCriticalSection": (crit, 1), "kernel32.dll!LeaveCriticalSection": (crit, 1),
           "d3d9.dll!D3DPERF_EndEvent": (end_event, 0)}

CASES = [{"name": "CL_DrawScreen", "ret": "void", "builds": ["CoDMPServer_PC", "t6mp_msstore"], "fakes": FAKES,
          "observe": SEEN, "imports": IMPORTS, "inputs": inputs(408)}]


# --- SCR_DrawSmallStringExt (server 0050FD50): the console font from cls, its height faked, the draw observed
CONSOLE_FONT = 0x01237598 + 0x89B0  # cls.consoleFont


def small_setup(font, height):
    def run(w):
        w.u32(CONSOLE_FONT, font)
        S["height"] = height
    return run


CASES.append({"name": "SCR_DrawSmallStringExt", "ret": "void", "builds": ["CoDMPServer_PC"],
              "fakes": {"R_TextHeight": lambda mu: S["height"], "R_AddCmdDrawTextInternal": lambda mu: None},
              "observe": {"R_TextHeight": "q", "R_AddCmdDrawTextInternal": "siqfffffqi"},
              "inputs": [{"args": [x, y, b"Build 1.0.0 x", OBJECTS + 0x3000], "setup": small_setup(font, h)}
                         for x, y in ((0, 0), (4, 12), (-8, 700), (1919, -3), (2**31 - 1, 5))
                         for font, h in ((0x00C00000, 16), (0x00C00040, 0), (0, 24), (0x00C00000, -7))]})
