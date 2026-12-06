"""client_mp/cl_scrn_mp.cpp: SCR_UpdateScreen (Store MP and ZM).

Every Win32 call it makes (timeGetTime, Sleep, SetEvent, GetCurrentThreadId, atoi) is modelled and logged, and its
callees faked and observed: R_SyncRenderThread, CL_SetupViewport, Sys_GetEvent (a script of event types, written into
the caller's sysEvent_t), Store_UI_LuiRefreshA, SND_PossiblyUpdate, SCR_UpdateFrame. The inputs cover each connection
state around the throttle's boundaries (16 and 33 ms, a clock that went backwards), the resize the render thread asks
for (its flag cleared after some sleeps, as the render thread would), the message pump while loading, connected or
sending stats (with and without flag 8), the error with long_blocking_call as a bool or a string, the screen not yet
initialized, and the LUI refresh's two counters.
"""
import random
import struct

from unicorn import x86_const as x86

import symbols
from harness import OBJECTS, TLS_BLOCK

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
STATE = {}
LOG = OBJECTS + 0x1F0000  # count, then (tag, value) pairs
STRINGS = OBJECTS + 0x1E0000
CHEATS_DVAR = OBJECTS + 0x1E1000  # long_blocking_call's dvar


def va(build, name):
    hit = symbols.resolve(build, name)
    assert hit, f"{name} not identified in {build}"
    return hit[0]


def log(m, tag, value=0):
    n = struct.unpack("<I", bytes(m.mu.mem_read(LOG, 4)))[0]
    m.program_write(LOG + 8 + 16 * n, struct.pack("<QQ", tag, value))
    m.program_write(LOG, struct.pack("<I", n + 1))


def rcx(mu):
    return mu.reg_read(x86.UC_X86_REG_RCX)


def ret(mu, value):
    mu.reg_write(x86.UC_X86_REG_RAX, value)


def time_get_time(m, mu):
    log(m, 0x7167)
    ret(mu, STATE["time"] & 0xFFFFFFFF)


def sleep(m, mu):
    log(m, 0x51EE, rcx(mu) & 0xFFFFFFFF)
    if STATE["resize_sleeps"] is not None:
        STATE["resize_sleeps"] -= 1
        if STATE["resize_sleeps"] <= 0:  # the render thread has resized
            m.program_write(STATE["doResize"], b"\0")
            STATE["resize_sleeps"] = None
    elif STATE["sleeps"] > 40:  # a wait that never ends: both runs stop
        m.end_call()
    STATE["sleeps"] += 1


def set_event(m, mu):
    log(m, 0xE7, rcx(mu))
    ret(mu, 1)


def thread_id(m, mu):
    log(m, 0x7D)
    ret(mu, STATE["tid"])


def atoi(m, mu):
    text = bytes(m.mu.mem_read(rcx(mu), 16)).split(b"\0")[0]
    log(m, 0xA701, int(text or b"0"))
    ret(mu, int(text or b"0") & 0xFFFFFFFF)


IMPORTS = {"winmm.dll!timeGetTime": (time_get_time, 0), "kernel32.dll!Sleep": (sleep, 1),
           "kernel32.dll!SetEvent": (set_event, 1), "kernel32.dll!GetCurrentThreadId": (thread_id, 0),
           "api-ms-win-crt-convert-l1-1-0.dll!atoi": (atoi, 1)}


def get_event(mu):
    out = rcx(mu)
    script = STATE["events"]
    ev_type = script.pop(0) if script else 0
    mu.mem_write(out, struct.pack("<iiiiiiQ", 0x1234, ev_type, 7, 8, 0, 0, 0))
    return out


FAKES = {"R_SyncRenderThread": lambda mu: 0, "CL_SetupViewport": lambda mu: 0, "Sys_GetEvent": get_event,
         "Store_UI_LuiRefreshA": lambda mu: 0, "SND_PossiblyUpdate": lambda mu: 0, "SCR_UpdateFrame": lambda mu: 0}
OBSERVE = {"R_SyncRenderThread": "", "CL_SetupViewport": "", "Sys_GetEvent": "", "Store_UI_LuiRefreshA": "i",
           "SND_PossiblyUpdate": "i", "SCR_UpdateFrame": ""}


def setup(build, p):
    def run(w):
        dx = va(build, "dx")
        STATE.update(time=p["time"], tid=p["tid"], events=list(p["events"]), sleeps=0,
                     resize_sleeps=p["resize_sleeps"] if p["resize"] else None, doResize=dx + 0x486)
        w.write(va(build, "t6s@client_mp/cl_scrn_mp.cpp@@updateScreenCalled"), bytes([p["called"]]))
        w.write(va(build, "t6s@client_mp/cl_scrn_mp.cpp@@s_lastUpdateScreenTime"), struct.pack("<i", p["last"]))
        w.write(va(build, "t6s@win32/win_shared.cpp@Sys_Milliseconds@initialized"), struct.pack("<i", p["init"]))
        w.write(va(build, "sys_timeBase"), struct.pack("<i", p["base"]))
        ui = va(build, "clientUIActives")
        w.write(ui, struct.pack("<Iii", p["flags"] & 0xFFFFFFFF, 0, p["state"]))
        w.write(dx + 0x485, bytes([p["resize"], p["resize"]]))
        w.write(TLS_BLOCK + 0x3C, struct.pack("<I", p["cached"]))
        w.write(va(build, "t6s@qcommon/threads.cpp@@threadId"), struct.pack("<I", p["main"]))
        w.write(va(build, "t6s@qcommon/threads.cpp@@renderEvent"), struct.pack("<Q", 0xE0E7))
        w.write(va(build, "vidConfig"), bytes(range(0x40, 0x80)))
        w.write(va(build, "cgsArray"), struct.pack("<Q", OBJECTS + 0x1000 if p["cgs"] else 0))
        w.write(va(build, "com_errorEntered"), struct.pack("<i", p["error"]))
        if p["blocking"] is None:
            w.write(va(build, "long_blocking_call"), struct.pack("<Q", 0))
        else:
            kind, value = p["blocking"]
            w.write(va(build, "long_blocking_call"), struct.pack("<Q", CHEATS_DVAR))
            w.write(CHEATS_DVAR + 0x18, struct.pack("<I", kind))
            if kind == 1:
                w.write(CHEATS_DVAR + 0x20, bytes([value]))
            else:
                w.write(STRINGS, value + b"\0")
                w.write(CHEATS_DVAR + 0x20, struct.pack("<Q", STRINGS))
                w.write(CHEATS_DVAR + 0x14, struct.pack("<I", 1 << 14))
        w.write(va(build, "scr_initialized"), struct.pack("<i", p["scr"]))
        r_glob = va(build, "r_glob")
        w.write(r_glob + 0x10, struct.pack("<i", p["nesting"]))
        w.write(r_glob + 0x18, struct.pack("<i", p["lui"]))
    return run


def inputs(build):
    r = random.Random(0x1401BE780)
    out = []
    base = {"called": 0, "time": 100000, "last": 0, "init": 1, "base": 0, "flags": 0, "state": 10, "resize": 0,
            "resize_sleeps": 1, "tid": 0x111, "cached": 0x111, "main": 0x111, "events": [], "cgs": 1, "error": 0,
            "blocking": None, "scr": 1, "nesting": 0, "lui": 0}
    # the throttle: each state, around both limits
    for state in range(11):
        for gap in (-1, 0, 1, 15, 16, 17, 32, 33, 34, 1000, -0x80000000):
            out.append(dict(base, state=state, last=100000 - gap if gap != -0x80000000 else 0x7FFFFFFF))
    out.append(dict(base, called=1))
    out.append(dict(base, init=0, state=0, last=5))  # the clock's first read sets its base
    # the resize
    for tid, cached, main in ((0x111, 0x111, 0x111), (0x111, 0, 0x111), (0x222, 0, 0x111), (0x111, 0x222, 0x111)):
        for sleeps in (1, 3):
            for cgs in (0, 1):
                out.append(dict(base, resize=1, tid=tid, cached=cached, main=main, resize_sleeps=sleeps, cgs=cgs))
    # the message pump, the error and the frame
    for state in (5, 6, 7, 8, 9, 10):
        for flags in (0, 8, 0xFFFFFFF7, 0xFFFFFFFF):
            out.append(dict(base, state=state, flags=flags, events=[3, 1, 0, 5], last=-1000))
    for error in (0, 1, -1):
        for blocking in (None, (1, 0), (1, 1), (8, b"0"), (8, b"1"), (8, b"")):
            for scr in (0, 1):
                out.append(dict(base, error=error, blocking=blocking, scr=scr))
    for nesting in (-1, 0, 1, 2):
        for lui in (-1, 0, 1):
            out.append(dict(base, nesting=nesting, lui=lui))
    for _ in range(200):
        p = dict(base)
        p.update(state=r.randrange(11), time=r.getrandbits(32), last=r.getrandbits(31) - (1 << 30), init=r.randrange(2),
                 base=r.getrandbits(31), flags=r.getrandbits(32), resize=r.random() < 0.2,
                 resize_sleeps=r.randrange(1, 5), tid=r.choice([0x111, 0x222]), cached=r.choice([0, 0x111, 0x222]),
                 events=[r.randrange(4) for _ in range(r.randrange(4))], cgs=r.randrange(2),
                 error=r.choice([0, 0, 1]), blocking=r.choice([None, (1, 0), (1, 1), (8, b"1")]),
                 scr=r.choice([0, 1, 1]), nesting=r.randrange(-1, 3), lui=r.randrange(-1, 3))
        p["time"] = p["last"] + p["base"] + r.choice([0, 5, 16, 20, 33, 40, 100000])
        out.append(p)
    return [{"args": [], "setup": setup(build, p)} for p in out]


CASES = [{"name": "SCR_UpdateScreen", "ret": "void", "builds": BUILDS, "imports": IMPORTS, "fakes": FAKES,
          "observe": OBSERVE, "inputs": [], "by_build": {b: {"inputs": inputs(b)} for b in BUILDS}}]
