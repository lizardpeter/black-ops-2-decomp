"""win32/win_wndproc.cpp: MainWndProc, the Store build's window procedure.

The Win32 calls are modelled here and logged, in order, into the harness's OBJECTS region (compared); the engine
callees are faked and observed; the swap chain comes from com.py's model. Each input is one message with the
state that message reads (dvars, mouse, window, renderer, cursor tables).

WM_ENDSESSION with ENDSESSION_CLOSEAPP is not tested: Com_Quit_f does not return, and the original's call is the
function's last instruction.
"""
import random
import struct

from unicorn import x86_const as x86

from com import ComModel
from harness import OBJECTS, TLS_BLOCK

from store_globals import at  # Store MP globals at the build under test
STORE = "t6mp_msstore"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
STATE = {}
rng = random.Random(1999)

G_WV = at(0x1421E4510)              # WinVars_t: hWnd +0x10, activeApp +0x20, isMinimized +0x24, sysMsgTime +0x38
S_WMV = at(0x14420E658)             # WinMouseVars_t: oldButtonState +0, mouseActive +0xC, mouseInitialized +0xD
IN_APPACTIVE = at(0x14420D61C)
CENTER_X, CENTER_Y = at(0x14420E668), at(0x14420D59C)
SHOW_CURSOR, SHOW_GAME_CURSOR = at(0x1421E2460), at(0x142121314)
CURSOR_TYPE = at(0x1421212EC)
DISPLAY_SIZE = at(0x142CB7C80) + 0x89D8  # cls.vidConfig.displayWidth, displayHeight
CURSORS_800, CURSORS = at(0x1444DCFD8), at(0x1444DCFB0)
ARROW, GUARD, SIZING = at(0x1444DCFA0), at(0x1444DCFA8), at(0x1444DCFAC)
DISABLE_VID_RESTART, STORE_140E61798, RENDERER_INIT = at(0x1441FC3CA), at(0x140E61798), at(0x1427E7511)
PRIMARY, VIDCONFIG = at(0x140A53D88), at(0x14282E5C0)
TIME_BASE, TIME_INIT = at(0x1421E448C), at(0x14449E974)
DX = at(0x1427F1D80)
SWAP_CHAIN, WINDOWS, NEED_RESIZE, IGNORE_RESIZE, RES_TABLE = (DX + 0x3C7F8, DX + 0x3C7D8, DX + 0x485, DX + 0x487,
                                                              DX + 0x1CF20)
EPOCH = TLS_BLOCK + 0xC         # the CRT's _Init_thread_epoch
DVAR_SLOTS = {"in_mouse": at(0x1421E2468), "r_fullscreen": at(0x1427E7230), "r_previousFullscreen": at(0x1427E7280),
              "vid_xpos": at(0x1427E7288), "vid_ypos": at(0x1427E7278), "r_mode": at(0x1427E6F98), "cl_paused": at(0x141F04888),
              "r_autopriority": at(0x144211810)}
MSH_MOUSEWHEEL = at(0x144211808)

HWND, OTHER = 0x5150, 0x9999
BASE = OBJECTS + 0x1C0000
DVARS = BASE                    # 0x80 bytes per dvar (x64: type +0x18, modified +0x1C, current +0x20)
REGISTERED = BASE + 0x800       # the dvar _Dvar_RegisterBool hands back
STRINGS = BASE + 0x1000         # the resolution names
LOG = BASE + 0x2000             # count, then 16-byte entries
TIME = BASE + 0x1F00            # timeGetTime's clock
DVAR_STRINGS = BASE + 0x1800    # string dvars' values

SIGS = {("IDXGISwapChain", 10 * 8): "ip", ("IDXGISwapChain", 11 * 8): "pp"}

WM = {"CREATE": 1, "DESTROY": 2, "MOVE": 3, "SIZE": 5, "ACTIVATE": 6, "SETFOCUS": 7, "KILLFOCUS": 8, "CLOSE": 0x10,
      "QUERYENDSESSION": 0x11, "ENDSESSION": 0x16, "SETCURSOR": 0x20, "GETMINMAXINFO": 0x24, "DISPLAYCHANGE": 0x7E,
      "KEYDOWN": 0x100, "KEYUP": 0x101, "CHAR": 0x102, "DEADCHAR": 0x103, "SYSKEYDOWN": 0x104, "SYSKEYUP": 0x105,
      "SYSCOMMAND": 0x112, "MOUSEMOVE": 0x200, "LBUTTONDOWN": 0x201, "LBUTTONUP": 0x202, "RBUTTONDOWN": 0x204,
      "RBUTTONUP": 0x205, "MBUTTONDOWN": 0x207, "MBUTTONUP": 0x208, "MOUSEWHEEL": 0x20A, "XBUTTONDOWN": 0x20B,
      "XBUTTONUP": 0x20C, "POWERBROADCAST": 0x218, "WTSSESSION_CHANGE": 0x2B1, "PAINT": 0xF}
RESOLUTIONS = ["640x480", "800x600", "1280x720", "1920x1080"]


def arg(mu, i):
    if i < 4:
        return mu.reg_read((x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9)[i])
    return struct.unpack("<Q", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RSP) + 8 + 8 * i, 8)))[0]


def sarg(mu, i):
    return struct.unpack("<i", struct.pack("<I", arg(mu, i) & 0xFFFFFFFF))[0]


def result(mu, value):
    mu.reg_write(x86.UC_X86_REG_RAX, value & 0xFFFFFFFFFFFFFFFF)


def log(*values):
    """Appends an effect (tag, then up to three values) to the compared log."""
    m = STATE["m"]
    n = struct.unpack("<I", bytes(m.mu.mem_read(LOG, 4)))[0]
    vals = [v & 0xFFFFFFFFFFFFFFFF for v in values] + [0, 0, 0, 0]
    m.program_write(LOG + 0x10 + n * 0x20, struct.pack("<QQQQ", *vals[:4]))
    m.program_write(LOG, struct.pack("<I", n + 1))


def rect_at(mu, va):
    return struct.unpack("<iiii", bytes(mu.mem_read(va, 16)))


# -- Win32, modelled
def SetThreadExecutionState(m, mu):
    log(0x5E5, arg(mu, 0) & 0xFFFFFFFF)
    result(mu, 0x80000000)


def DefWindowProcA(m, mu):
    log(0xDEF, arg(mu, 0), arg(mu, 1) & 0xFFFFFFFF, arg(mu, 2))
    log(0xDE0, arg(mu, 3))
    result(mu, 0x7700 + (arg(mu, 1) & 0xFF))


def RegisterWindowMessageA(m, mu):
    log(0x4E6, len(m.read_cstr(arg(mu, 0))) if hasattr(m, "read_cstr") else 0)
    result(mu, 0xC0DE)


def WTSRegisterSessionNotification(m, mu):
    log(0x575, arg(mu, 0), arg(mu, 1) & 0xFFFFFFFF)
    result(mu, 1)


def WTSUnRegisterSessionNotification(m, mu):
    log(0x576, arg(mu, 0))
    result(mu, 1)


def GetWindowLongA(m, mu):
    log(0x6E7, arg(mu, 0), sarg(mu, 1))
    result(mu, STATE["style"])


def AdjustWindowRect(m, mu):
    l, t, r, b = rect_at(mu, arg(mu, 0))
    style = arg(mu, 1) & 0xFFFFFFFF
    log(0xAD7, l, t, style)
    if style & 0x00C00000:  # a caption and borders
        l, t, r, b = l - 8, t - 31, r + 8, b + 8
    mu.mem_write(arg(mu, 0), struct.pack("<iiii", l, t, r, b))
    result(mu, 1)


def GetForegroundWindow(m, mu):
    result(mu, STATE["foreground"])


def ShowCursor(m, mu):
    count = STATE["show_count"] + (1 if arg(mu, 0) & 0xFFFFFFFF else -1)
    STATE["show_count"] = count
    log(0x5C0, count)
    result(mu, count & 0xFFFFFFFF)


def GetClientRect(m, mu):
    log(0x6C7, arg(mu, 0))
    mu.mem_write(arg(mu, 1), struct.pack("<iiii", *STATE["client"]))
    result(mu, 1)


def ShowWindow(m, mu):
    log(0x5A0, arg(mu, 0), sarg(mu, 1))
    result(mu, 1)


def SetPriorityClass(m, mu):
    log(0x9C1, arg(mu, 0), arg(mu, 1) & 0xFFFFFFFF)
    result(mu, 1)


def GetCurrentProcess(m, mu):
    result(mu, 0xFFFFFFFFFFFFFFFF)


def LoadCursorA(m, mu):
    log(0x1C0, arg(mu, 0), arg(mu, 1))
    result(mu, 0xC0000 + arg(mu, 1))


def GetModuleHandleA(m, mu):
    log(0x40D, arg(mu, 0))
    result(mu, 0x140000000)


def SetCursor(m, mu):
    log(0x5E7, arg(mu, 0))
    result(mu, 0)


def MonitorFromWindow(m, mu):
    log(0x302, arg(mu, 0), arg(mu, 1) & 0xFFFFFFFF)
    result(mu, 0x3330)


def GetMonitorInfoA(m, mu):
    size = struct.unpack("<I", bytes(mu.mem_read(arg(mu, 1), 4)))[0]
    log(0x301, arg(mu, 0), size)
    mu.mem_write(arg(mu, 1) + 4, struct.pack("<iiii", *STATE["monitor"]) + struct.pack("<iiii", *STATE["monitor"])
                 + struct.pack("<I", 1))
    result(mu, 1)


def GetWindowRect(m, mu):
    log(0x6E8, arg(mu, 0))
    mu.mem_write(arg(mu, 1), struct.pack("<iiii", *STATE["window"]))
    result(mu, 1)


def MoveWindow(m, mu):
    log(0x307, arg(mu, 0), sarg(mu, 1), sarg(mu, 2))
    log(0x308, sarg(mu, 3), sarg(mu, 4), sarg(mu, 5))
    result(mu, 1)


def SetCursorPos(m, mu):
    log(0x5C9, sarg(mu, 0), sarg(mu, 1))
    result(mu, 1)


def atoi(m, mu):
    text = bytes(mu.mem_read(arg(mu, 0), 16)).split(b"\0")[0]
    result(mu, int(text) if text.lstrip(b"-").isdigit() else 0)


def timeGetTime(m, mu):
    now = struct.unpack("<I", bytes(mu.mem_read(TIME, 4)))[0] + 16
    m.program_write(TIME, struct.pack("<I", now))
    result(mu, now)


IMPORTS = {f"{dll}.dll!{f.__name__}": (f, n) for dll, f, n in [
    ("kernel32", SetThreadExecutionState, 1), ("user32", DefWindowProcA, 4), ("user32", RegisterWindowMessageA, 1),
    ("wtsapi32", WTSRegisterSessionNotification, 2), ("wtsapi32", WTSUnRegisterSessionNotification, 1),
    ("user32", GetWindowLongA, 2), ("user32", AdjustWindowRect, 3), ("user32", GetForegroundWindow, 0),
    ("user32", ShowCursor, 1), ("user32", GetClientRect, 2), ("user32", ShowWindow, 2),
    ("kernel32", SetPriorityClass, 2), ("kernel32", GetCurrentProcess, 0), ("user32", LoadCursorA, 2),
    ("kernel32", GetModuleHandleA, 1), ("user32", SetCursor, 1), ("user32", MonitorFromWindow, 2),
    ("user32", GetMonitorInfoA, 2), ("user32", GetWindowRect, 2), ("user32", MoveWindow, 6),
    ("user32", SetCursorPos, 2), ("winmm", timeGetTime, 0), ("api-ms-win-crt-convert-l1-1-0", atoi, 1)]}


# -- engine callees, faked
def map_key(mu):
    return STATE["key"]


def register_bool(mu):
    return REGISTERED


def wnd_parms(mu):
    STATE["m"].program_write(arg(mu, 0), struct.pack("<QiBxxxiiiiii", 0xAAAA, 60, 1, 10, 20, 1280, 720, 1280, 720))  # the whole 0x28 bytes


def update_style(mu):
    hwnd, hz, fullscreen = struct.unpack("<QiB", bytes(mu.mem_read(arg(mu, 0), 13)))
    log(0x57E, hwnd, hz, fullscreen)
    log(0x57F, *struct.unpack("<iiii", bytes(mu.mem_read(arg(mu, 0) + 0x10, 16)))[:3])


def snprintf(mu):
    """_snprintf (140101390) with WM_SIZE's "%ix%i": the UCRT formatter under it is an import the emulator lacks."""
    text = f"{struct.unpack('<i', struct.pack('<I', arg(mu, 3) & 0xFFFFFFFF))[0]}x" \
           f"{struct.unpack('<i', struct.pack('<I', arg(mu, 4) & 0xFFFFFFFF))[0]}".encode()
    STATE["m"].program_write(arg(mu, 0), text[:(arg(mu, 1) & 0xFFFFFFFF) - 1] + b"\0")
    return len(text)


def init_header(mu):
    guard = arg(mu, 0)
    if struct.unpack("<i", bytes(mu.mem_read(guard, 4)))[0] == 0:
        STATE["m"].program_write(guard, struct.pack("<i", -1))


def init_footer(mu):
    STATE["m"].program_write(arg(mu, 0), struct.pack("<i", 9))
    STATE["m"].program_write(EPOCH, struct.pack("<i", 9))


FAKES = {"Sys_QueueEvent": lambda mu: None, "MapKey": map_key, "Key_ClearStates": lambda mu: None,
         "Com_LocalClient_LastInput_Set": lambda mu: None, "Cbuf_AddText": lambda mu: None,
         "R_SetFullscreenOutput": lambda mu: None, "R_CheckVidRestartDvars": lambda mu: None,
         "R_SetWndParms": wnd_parms, "R_UpdateWindowStyle": update_style, "Dvar_SetIntFromSource": lambda mu: None,
         "_Dvar_RegisterBool": register_bool, "_snprintf": snprintf, "_Init_thread_header": init_header, "_Init_thread_footer": init_footer}
SEEN = {"Sys_QueueEvent": "iiiiiq", "MapKey": "qq", "Key_ClearStates": "i", "Com_LocalClient_LastInput_Set": "ii",
        "Cbuf_AddText": "is", "R_SetFullscreenOutput": "", "R_CheckVidRestartDvars": "", "R_SetWndParms": "x",
        "R_UpdateWindowStyle": "x", "Dvar_SetIntFromSource": "qii", "_Dvar_RegisterBool": "sbis", "_snprintf": "xisii",
        "_Init_thread_header": "q", "_Init_thread_footer": "q"}


def dvar(w, name, index, value, dtype):
    """A dvar of type dtype (1 bool, 2 float, 6/7 int, 0 string) holding value, or no dvar at all (None). The
    inlined Dvar_GetInt/Dvar_GetBool read each type their own way."""
    slot = DVAR_SLOTS[name]
    if value is None:
        w.write(slot, struct.pack("<Q", 0))
        return
    va = DVARS + index * 0x80
    if dtype == 1:
        current = struct.pack("<B", value != 0) + bytes(3)
    elif dtype == 2:
        current = struct.pack("<f", value + 0.75)
    elif dtype == 0:
        w.write(DVAR_STRINGS + index * 0x10, str(value).encode() + b"\0")
        current = struct.pack("<Q", DVAR_STRINGS + index * 0x10)
    else:
        current = struct.pack("<i", value)
    w.write(va + 0x18, struct.pack("<iB", dtype, 1))  # type, modified
    w.write(va + 0x20, current + bytes(16 - len(current)))
    w.write(slot, struct.pack("<Q", va))


def setup(p):
    def run(w):
        STATE.clear()
        STATE.update(m=w.m, key=p["key"], style=p["style"], foreground=p["foreground"], show_count=p["show_count"],
                     client=p["client"], monitor=p["monitor"], window=p["window"])
        model = ComModel(SIGS)
        model.install(w.m)
        swap = model.new("IDXGISwapChain")

        def get_fullscreen(call):
            call.write(call.arg(0), struct.pack("<i", p["fs_state"]))
            return 0
        model.results[("IDXGISwapChain", 11 * 8)] = get_fullscreen
        w.write(LOG, bytes(0x10))
        w.write(TIME, struct.pack("<I", 5000))
        for i, name in enumerate(DVAR_SLOTS):
            dvar(w, name, i, p["dvars"][name], p["types"][name])
        w.write(REGISTERED + 0x18, struct.pack("<iB", 1, 0))
        w.write(MSH_MOUSEWHEEL, struct.pack("<I", p["msh"]))
        w.write(G_WV + 0x10, struct.pack("<Q", HWND))
        w.write(G_WV + 0x20, struct.pack("<ii", p["active_app"], p["minimized"]))
        w.write(G_WV + 0x38, struct.pack("<I", 0x1234))
        w.write(S_WMV, struct.pack("<iiiBB", p["old_buttons"], 7, 8, p["mouse_active"], p["mouse_init"]))
        w.write(IN_APPACTIVE, struct.pack("<i", 1 - p["active_app"]))
        w.write(CENTER_X, struct.pack("<i", 3))
        w.write(CENTER_Y, struct.pack("<i", 4))
        w.write(SHOW_CURSOR, struct.pack("<i", p["show"]))
        w.write(SHOW_GAME_CURSOR, struct.pack("<i", p["show_game"]))
        w.write(CURSOR_TYPE, struct.pack("<i", p["cursor_type"]))
        w.write(DISPLAY_SIZE, struct.pack("<ii", *p["ui"]))
        w.write(CURSORS_800, b"".join(struct.pack("<Q", c) for c in p["cache_800"]))
        w.write(CURSORS, b"".join(struct.pack("<Q", c) for c in p["cache"]))
        w.write(ARROW, struct.pack("<Q", p["arrow"]))
        w.write(GUARD, struct.pack("<i", p["guard"]))
        w.write(EPOCH, struct.pack("<i", p["epoch"]))
        w.write(SIZING, bytes([p["sizing"]]))
        w.write(DISABLE_VID_RESTART, bytes([p["disable_restart"]]))
        w.write(STORE_140E61798, struct.pack("<i", p["mode8"]))
        w.write(RENDERER_INIT, bytes([p["renderer"]]))
        w.write(PRIMARY, struct.pack("<i", 0))
        w.write(VIDCONFIG, struct.pack("<II", *p["scene"]))
        w.write(TIME_INIT, struct.pack("<i", p["time_init"]))
        w.write(TIME_BASE, struct.pack("<i", 100))
        w.write(SWAP_CHAIN, struct.pack("<Q", swap if p["swap"] else 0))
        w.write(WINDOWS, struct.pack("<QQ", 0x6160, swap))
        w.write(NEED_RESIZE, bytes([0]))
        w.write(IGNORE_RESIZE, bytes([p["ignore_resize"]]))
        names = p["resolutions"]
        for i, name in enumerate(names):
            w.write(STRINGS + i * 0x20, name.encode() + b"\0")
        w.write(RES_TABLE, b"".join(struct.pack("<Q", STRINGS + i * 0x20) for i in range(len(names))) + bytes(8))
    return run


def wparam_for(msg):
    if msg in (WM["MOUSEMOVE"], WM["LBUTTONDOWN"], WM["LBUTTONUP"], WM["RBUTTONDOWN"], WM["RBUTTONUP"],
               WM["MBUTTONDOWN"], WM["MBUTTONUP"], WM["XBUTTONDOWN"], WM["XBUTTONUP"]):
        return rng.choice([0, 1, 2, 3, 0x10, 0x20, 0x40, 0x73, 0x8, 0x4, rng.randrange(0x80)])
    if msg == WM["MOUSEWHEEL"]:
        return rng.choice([120 << 16, (-120 & 0xFFFF) << 16, 0, 1 << 16, 0x8000 << 16, (240 << 16) | 0x8])
    if msg == WM["ACTIVATE"]:
        return rng.choice([0, 1, 2, 0x10000, 0x10001, 0x10002, 0xFFFF0000])
    if msg == WM["SIZE"]:
        return rng.choice([0, 1, 2, 4])
    if msg in (WM["KEYDOWN"], WM["SYSKEYDOWN"], WM["KEYUP"], WM["SYSKEYUP"], WM["CHAR"]):
        return rng.choice([0xD, 0xD, 0x41, 0x1B, 0x20, 0x7A, 0x12, 0x3F])
    if msg == WM["SYSCOMMAND"]:
        return rng.choice([0xF140, 0xF140, 0xF020, 0xF060])
    if msg == WM["POWERBROADCAST"]:
        return rng.choice([0, 1, 2, 4, 7, 0x12])
    if msg == WM["WTSSESSION_CHANGE"]:
        return rng.choice([7, 7, 8, 8, 1, 5])
    return rng.choice([0, 1, 0x1234])


def lparam_for(msg):
    if msg == WM["SETCURSOR"]:
        return rng.choice([1, 1, 1, 2, 0x2000001, 0x02000000 | 12])
    if msg in (WM["QUERYENDSESSION"], WM["ENDSESSION"]):
        return rng.choice([0, 0x40000000, 0x80000000] + ([1] if msg == WM["QUERYENDSESSION"] else []))
    if msg == WM["MOVE"]:
        return rng.choice([(50 << 16) | 100, (31 << 16) | 8, ((-20 & 0xFFFF) << 16) | (-1900 & 0xFFFF), 0])
    if msg == WM["GETMINMAXINFO"]:
        return BASE + 0x3000
    return rng.choice([0, 1, 0x001C0001, 0xC01C0001, 0x20380001])


def params(n=900, alt_enter=80):
    """(args, p) for every input: the message's arguments and setup(p)'s memory picture."""
    out = []
    messages = list(WM.values()) + [0xC0DE, 0xC0DE]
    for k in range(n + alt_enter):
        msg = messages[k % len(messages)] if k < 3 * len(messages) else rng.choice(messages)
        if k >= n:
            msg = WM["SYSKEYDOWN"]
        lparam = lparam_for(msg)
        if msg == WM["ENDSESSION"] and lparam == 1:
            lparam = 0
        wparam = wparam_for(msg) if msg != 0xC0DE else rng.choice([0, 1, 120, 0xFFFFFF88, 0x80000000])
        fullscreen = rng.choice([0, 1, 1, 2, None])
        if k >= n:  # Alt+Enter, past its gates
            wparam, fullscreen = 0xD, rng.choice([0, 0, 1, 2])
        client = rng.choice([(0, 0, 1280, 720), (0, 0, 800, 600), (0, 0, 0, 0), (0, 0, 1920, 1080), (0, 0, 1024, 0),
                             (0, 0, 0, 768), (0, 0, 640, 480)])
        monitor = rng.choice([(0, 0, 1920, 1080), (1920, 0, 3200, 1024)])
        mw, mh = monitor[2] - monitor[0], monitor[3] - monitor[1]
        window = rng.choice([(100, 50, 100 + mw, 50 + mh), (0, 0, 1280, 720), (-8, -31, 1288, 728)])
        p = {"key": rng.choice([0, 0x41, 0x9D, 0x1B, 0x1A5]), "style": rng.choice([0x14CF0000, 0x80000000, 0]),
             "foreground": rng.choice([HWND, HWND, OTHER]), "show_count": rng.choice([-1, 0, 1, -3]),
             "client": client, "monitor": monitor, "window": window, "fs_state": rng.choice([0, 1]),
             "dvars": {"in_mouse": rng.choice([0, 1, 1, None]), "r_fullscreen": fullscreen,
                       "r_previousFullscreen": rng.choice([1, 2, None]), "vid_xpos": 5, "vid_ypos": 6, "r_mode": 3,
                       "cl_paused": rng.choice([0, 1, 2, -1, None]), "r_autopriority": rng.choice([0, 1, None])},
             "types": {name: rng.choice([1, 0] if name in ("in_mouse", "r_autopriority") else [6, 6, 7, 1, 2, 0])
                       for name in DVAR_SLOTS},
             "msh": rng.choice([0, 0xC0DE]), "active_app": rng.choice([0, 1]), "minimized": rng.choice([0, 0, 1]),
             "old_buttons": rng.choice([0, 1, 3, 0x10, 0x1F]), "mouse_active": rng.choice([0, 1]),
             "mouse_init": rng.choice([0, 1, 1]), "show": rng.choice([0, 0, 1]), "show_game": rng.choice([0, 1, 1]),
             "cursor_type": rng.randrange(5), "ui": rng.choice([(800, 600), (800, 600), (1280, 720), (800, 720)]),
             "cache_800": [rng.choice([0, 0, 0xF00 + i]) for i in range(5)],
             "cache": [rng.choice([0, 0, 0xE00 + i]) for i in range(5)], "arrow": rng.choice([0, 0xA770]),
             "guard": rng.choice([0, 0, 5, 0x7FFFFFFF]), "epoch": rng.choice([0x80000000 - 1, 5, 3]),
             "sizing": rng.choice([0, 0, 0, 1]), "disable_restart": 0 if k >= n else rng.choice([0, 0, 0, 1]),
             "mode8": 0 if k >= n else rng.choice([0, 0, 0, 8]), "renderer": rng.choice([0, 1, 1]),
             "scene": rng.choice([(1280, 720), (800, 600), client[2:]]), "time_init": rng.choice([0, 1]),
             # leaving exclusive fullscreen on WM_ACTIVATE needs a swap chain: the original faults without one (B0110)
             "swap": 1 if msg == WM["ACTIVATE"] else rng.choice([0, 1, 1, 1]), "ignore_resize": rng.choice([0, 0, 0, 1]),
             "resolutions": rng.choice([RESOLUTIONS, RESOLUTIONS[:2], []])}
        out.append(([HWND, msg, wparam, lparam], p))
    return out


PARAMS = params()


def inputs():
    return [{"args": args, "setup": setup(p)} for args, p in PARAMS]


CASES = [
    {"name": "MainWndProc", "ret": "int64", "builds": BUILDS, "fakes": FAKES, "observe": SEEN, "imports": IMPORTS,
     "inputs": inputs()},
]
