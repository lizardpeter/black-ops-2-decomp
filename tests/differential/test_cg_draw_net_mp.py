"""cgame_mp/cg_draw_net_mp.cpp: CG_DrawDisconnect (Store MP and ZM).

Its callees are faked and observed: UI_SafeTranslateString (the translated text), UI_GetFontHandleDefault (a font with
a chosen pixel height), R_TextWidth (a chosen width), UI_DrawTextPadding, Material_RegisterHandle, UI_DrawHandlePic,
Com_Error, and in ZM Com_SessionMode_CanPauseZombiesGame. The inputs cover each early return (server restarting, a demo
playing, each migration state, the screen being rendered to a file), the oldest command of the ring against the last
acknowledged command time and the cgame time on both sides of each limit, cmdNumber below 127 and wrapped, the Zombies
pause (cl_paused as an int, enum, bool, float and string dvar, or missing, and ZM's pausable game), and the text's placement
and width under different HUD scales, high-resolution screenshot scales and font heights.
"""
import random
import struct

from unicorn import x86_const as x86

import symbols
from harness import OBJECTS
from test_cl_input import floorf_import  # the recon calls floorf; the Store inlines it

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
STATE = {}
CG = OBJECTS                    # cg_t: renderScreen +0x14, nextSnap +0x30, time +0x4808C
CL = OBJECTS + 0x50000          # clientActive_t: cmds +0x42CC4 (0x3C each), cmdNumber +0x44AC4
CONN = OBJECTS + 0xA0000        # clientConnection_t: isServerRestarting +0x24554
SNAP = OBJECTS + 0xD0000        # snapshot_s: ps.commandTime +0x10
TEXT = OBJECTS + 0x100000
PAUSED = OBJECTS + 0x101000     # cl_paused's dvar_t
PAUSED_TEXT = OBJECTS + 0x101100
FONT = OBJECTS + 0x102000       # Font_s: pixelHeight +8
MATERIAL = OBJECTS + 0x103000


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def rcx(mu):
    return mu.reg_read(x86.UC_X86_REG_RCX)


def atoi(m, mu):
    text = bytes(m.mu.mem_read(rcx(mu), 16)).split(b"\0")[0]
    try:
        value = int(text)
    except ValueError:
        value = 0
    mu.reg_write(x86.UC_X86_REG_RAX, value & 0xFFFFFFFF)


IMPORTS = {"api-ms-win-crt-convert-l1-1-0.dll!atoi": (atoi, 1),
           "api-ms-win-crt-math-l1-1-0.dll!floorf": (floorf_import, 0)}


def fakes(build):
    out = {"UI_SafeTranslateString": lambda mu: TEXT, "UI_GetFontHandleDefault": lambda mu: FONT,
           "R_TextWidth": lambda mu: STATE["width"], "UI_DrawTextPadding": lambda mu: 0,
           "Material_RegisterHandle": lambda mu: MATERIAL, "UI_DrawHandlePic": lambda mu: 0,
           "Com_Error": lambda mu: 0}
    if build == "t6zm_msstore":
        out["Com_SessionMode_CanPauseZombiesGame"] = lambda mu: STATE["canPause"]
    return out


def observe(build):
    out = {"UI_SafeTranslateString": "s", "UI_GetFontHandleDefault": "f", "R_TextWidth": "xsiq",
           "UI_DrawTextPadding": "iqsiqffiifqif", "Material_RegisterHandle": "sibi",
           "UI_DrawHandlePic": "qffffiiqq", "Com_Error": "isii"}
    if build == "t6zm_msstore":
        out["Com_SessionMode_CanPauseZombiesGame"] = ""
    return out


def setup(build, p):
    def run(w):
        STATE.update(width=p["width"], canPause=p["canPause"])
        w.write(va(build, "clientConnections"), struct.pack("<Q", CONN))
        w.write(CONN + 0x24554, bytes([p["restart"]]))
        w.write(va(build, "demo") + 0x88, struct.pack("<i", p["demo"]))
        w.write(va(build, "clientUIActives") + 0x10, struct.pack("<i", p["migration"]))
        w.write(va(build, "cgArray"), struct.pack("<Q", CG))
        w.write(CG + 0x14, struct.pack("<i", p["renderScreen"]))
        w.write(CG + 0x30, struct.pack("<Q", SNAP))
        w.write(CG + 0x4808C, struct.pack("<i", p["time"]))
        w.write(SNAP + 0x10, struct.pack("<i", p["commandTime"]))
        w.write(va(build, "clients"), struct.pack("<Q", CL))
        w.write(va(build, "cl_maxLocalClients"), struct.pack("<i", 1))
        w.write(CL + 0x44AC4, struct.pack("<i", p["cmdNumber"]))
        for i, t in enumerate(p["ring"]):
            w.write(CL + 0x42CC4 + 0x3C * i, struct.pack("<i", t) + bytes(range(4, 0x3C)))
        w.write(va(build, "t6s@qcommon/com_sessionmodes.cpp@@sSessionModeState"), struct.pack("<I", p["modes"]))
        if p["paused"] is None:
            w.write(va(build, "cl_paused"), struct.pack("<Q", 0))
        else:
            kind, value = p["paused"]
            w.write(va(build, "cl_paused"), struct.pack("<Q", PAUSED))
            w.write(PAUSED + 0x18, struct.pack("<I", kind))
            if kind == 8:  # a string dvar: atoi
                w.write(PAUSED_TEXT, value + b"\0")
                w.write(PAUSED + 0x20, struct.pack("<Q", PAUSED_TEXT))
            elif kind == 2:
                w.write(PAUSED + 0x20, struct.pack("<f", value))
            elif kind == 1:
                w.write(PAUSED + 0x20, bytes([value]))
            else:
                w.write(PAUSED + 0x20, struct.pack("<i", value))
        states = va(build, "clientGameStates")
        w.write(states, struct.pack("<iiiiii", 0, p["stateClient"], 0, p["context"], 0, 0))
        w.write(va(build, "scrPlaceView"), struct.pack("<ff", 1.5, p["virtualToRealY"]) + bytes(0x74))
        w.write(va(build, "s_hiResShot"), struct.pack("<iff", p["hires"], 2.0, p["hiresY"]))
        w.write(va(build, "cg_hudSplitscreenScale"), struct.pack("<f", p["hud"]))
        w.write(TEXT, b"Connection Interrupted\0")
        w.write(FONT + 8, struct.pack("<i", p["pixelHeight"]))
    return run


def params():
    """Every input's memory picture (setup(build, p) writes one)."""
    r = random.Random(0x1400DA680)
    # the ring entry 127 back from cmdNumber is (cmdNumber + 1) & 0x7F
    base = {"restart": 0, "demo": 0, "migration": 0, "renderScreen": 0, "time": 50000, "commandTime": 49000,
            "cmdNumber": 1000, "oldest": 49500, "modes": 0, "paused": None, "canPause": 0, "stateClient": 0,
            "context": 0, "virtualToRealY": 2.25, "hires": 0, "hiresY": 3.0, "hud": 1.0, "pixelHeight": 24,
            "width": 300}
    out = []
    for restart in (0, 1):
        for demo in (0, 1, 2, 3):
            for migration in (0, 1, 2, 3):
                for renderScreen in (0, 1, -1):
                    out.append(dict(base, restart=restart, demo=demo, migration=migration, renderScreen=renderScreen))
    # the oldest command against commandTime and the cgame time
    for oldest in (48999, 49000, 49001, 49999, 50000, 50001, 0, -1, 0x7FFFFFFF, -0x80000000):
        for commandTime in (48999, 49000, 49001, 50000, -0x80000000, 0x7FFFFFFF):
            out.append(dict(base, oldest=oldest, commandTime=commandTime))
    for cmdNumber in (0, 1, 126, 127, 128, 129, 255, 0x7FFFFFFF, -1, -0x80000000 + 5):
        out.append(dict(base, cmdNumber=cmdNumber))
    # the Zombies pause
    for modes in (0, 0x10, 0x1F, 0xFFFFFFEF, 0xFFFFFFFF):
        for paused in (None, (6, 0), (6, 1), (6, -1), (7, 0), (7, 2), (1, 0), (1, 1), (2, 0.0), (2, 0.9), (2, 1.0),
                       (2, -2.5), (8, b"0"), (8, b"1"), (8, b"x")):
            for canPause in (0, 1):
                out.append(dict(base, modes=modes, paused=paused, canPause=canPause))
    # placement and width
    for hud in (1.0, 0.75, 1.3):
        for hires in (0, 1):
            for pixelHeight in (12, 24, 48, 7):
                for width in (0, 1, 300, 641, 1281, -5):
                    out.append(dict(base, hud=hud, hires=hires, pixelHeight=pixelHeight, width=width))
    for stateClient, context in ((0, 0), (1, 0), (0, 1)):
        out.append(dict(base, stateClient=stateClient, context=context))
    for _ in range(300):
        p = dict(base)
        p.update(restart=r.random() < 0.05, demo=r.choice([0, 0, 0, 2]), migration=r.choice([0, 0, 0, 1, 3]),
                 renderScreen=r.random() < 0.05, time=r.randrange(-1000, 1 << 20), cmdNumber=r.randrange(0, 1 << 16),
                 modes=r.getrandbits(32), paused=r.choice([None, (6, 0), (6, 1), (1, 1), (2, 0.5), (8, b"1")]),
                 canPause=r.randrange(2), virtualToRealY=r.uniform(0.25, 4.0), hires=r.randrange(2),
                 hiresY=r.uniform(0.5, 4.0), hud=r.uniform(0.5, 1.5), pixelHeight=r.randrange(1, 64),
                 width=r.randrange(-10, 2000))
        p["commandTime"] = p["time"] - r.randrange(-200, 3000)
        p["oldest"] = p["time"] - r.randrange(-200, 3000)
        out.append(p)
    for p in out:
        ring = [r.randrange(-1000, 1 << 20) for _ in range(128)]
        ring[(p["cmdNumber"] + 1) & 0x7F] = p["oldest"]
        p["ring"] = ring
    return out


def inputs(build):
    return [{"args": [0], "setup": setup(build, p)} for p in params()]


CASES = [{"name": "CG_DrawDisconnect", "ret": "void", "builds": BUILDS, "imports": IMPORTS, "inputs": [],
          "by_build": {b: {"inputs": inputs(b), "fakes": fakes(b), "observe": observe(b)} for b in BUILDS}}]
