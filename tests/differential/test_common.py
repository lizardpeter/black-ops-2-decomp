"""qcommon/common.cpp (server; the Store build inlines Com_ViewScaleMsec, covered by CL_CreateCmd's Store test)."""
import random
import struct

SERVER = ["CoDMPServer_PC"]
SLOWMO = 0x01E29184  # g_slowmoCommon
NAN, INF = float("nan"), float("inf")


def slowmo(cur, enable, start, end, start_msec, end_msec):
    """The view fields of SlowMotionCommon (viewTimescale +0x1C ... viewEndMsec +0x34)."""
    data = struct.pack("<fB3xiffii", cur, enable, 0, start, end, start_msec, end_msec)
    return lambda w: w.write(SLOWMO + 0x1C, data)


def view_scale_inputs():
    """Ramps up and down, reaching and passing their end, equal ends, no duration, NaN and infinite values, results
    below the 0.001 floor, and the effect turned off."""
    rng = random.Random(6125)
    ramps = [(1.0, 1, 1.0, 0.25, 0, 500), (0.3, 1, 1.0, 0.25, 0, 500), (0.26, 1, 1.0, 0.25, 0, 500),
             (0.25, 1, 0.25, 1.0, 100, 600), (0.99, 1, 0.25, 1.0, 100, 600), (0.5, 1, 0.5, 0.5, 0, 100),
             (0.5, 1, 0.25, 1.0, 7, 7), (0.5, 0, 0.25, 1.0, 0, 100), (0.0, 0, 0.0, 1.0, 0, 100),
             (1e-6, 0, 0.0, 1.0, 0, 100), (NAN, 1, 0.25, 1.0, 0, 100), (0.5, 1, NAN, 1.0, 0, 100),
             (0.5, 1, 1.0, NAN, 0, 100), (0.5, 1, 1.0, 0.25, 0, 100), (NAN, 1, 1.0, 0.25, 0, 100),
             (0.5, 1, 0.25, 1.0, 100, 0), (INF, 1, 0.25, 1.0, 0, 100), (0.5, 1, -INF, INF, 0, 100),
             (NAN, 0, 0.25, 1.0, 0, 100), (-1.0, 0, 0.0, 0.0, 0, 0)]
    for _ in range(60):
        ramps.append((rng.uniform(0, 2), rng.randrange(2), rng.uniform(0, 2), rng.uniform(0, 2), rng.randrange(-50, 50),
                      rng.randrange(-50, 2000)))
    secs = (0.016, 0.0, 0.25, 1e-5, -0.016, NAN)
    return [{"args": [("f", sec)], "setup": slowmo(*r)} for r in ramps for sec in secs]


CASES = [
    {"name": "Com_ViewScaleMsec", "ret": "float", "builds": SERVER, "inputs": view_scale_inputs()},
]


# --- Com_EventLoop (server): the system's events from a scripted queue (Sys_GetEvent faked; it fills the caller's
# sysEvent_t); every handler faked and observed. A line from the console window (SE_CONSOLE) points at scratch text.
import random
import struct

from unicorn import x86_const as x86

EV = {}


def get_event(mu):
    out = struct.unpack("<I", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_ESP) + 4, 4)))[0]
    ev = EV["queue"].pop(0) if EV["queue"] else (0, 0, 0, 0, 0)
    time, kind, value, value2, ptr = ev
    mu.mem_write(out, struct.pack("<iiiiiI", time, kind, value, value2, 0, ptr))
    return out


def render_end(m, mu):
    m.observed.append(("D3DPERF_EndEvent",))
    mu.reg_write(x86.UC_X86_REG_EAX, 0)


def event_setup(queue, primary, render):
    def run(w):
        q = []
        for time, kind, value, value2, text in queue:
            q.append((time, kind, value, value2, w.cstr(text) if text is not None else 0))
        EV["queue"], EV["primary"], EV["render"] = q, primary, render
    return run


def event_inputs(n, seed):
    r = random.Random(seed)
    out = [{"args": [], "setup": event_setup([], 0, 1)}]
    for _ in range(n):
        q = []
        for _ in range(r.randint(1, 6)):
            kind = r.choice((1, 1, 2, 2, 3, 4, 7, -1))
            q.append((r.randint(0, 99999), kind, r.choice((96, 126, 13, 65, 0xA0, 300)), r.randint(0, 1),
                      r.choice(("map mp_raid", "", "quit")) if kind == 3 else None))
        out.append({"args": [], "setup": event_setup(q, r.choice((0, 2, -1)), r.randint(0, 1))})
    return out


EVENT_FAKES = {"Sys_GetEvent": get_event, "Com_LocalClients_GetPrimary": lambda mu: EV["primary"],
               "Sys_IsRenderThread": lambda mu: EV["render"], "PIXBeginNamedEvent": lambda mu: None,
               "Com_ClientPacketEvent": lambda mu: None, "CL_KeyEvent": lambda mu: None,
               "CL_CharEvent": lambda mu: None, "Cbuf_AddText": lambda mu: None, "Z_Free": lambda mu: None,
               "Com_Error": lambda mu: None}
EVENT_SEEN = {"PIXBeginNamedEvent": "is", "Com_ClientPacketEvent": "", "CL_KeyEvent": "iiii", "CL_CharEvent": "ii",
              "Cbuf_AddText": "is", "Z_Free": "si", "Com_Error": "isi", "Sys_IsRenderThread": ""}
CASES.append({"name": "Com_EventLoop", "ret": "void", "builds": SERVER, "fakes": EVENT_FAKES,
              "observe": EVENT_SEEN, "imports": {"d3d9.dll!D3DPERF_EndEvent": (render_end, 0)},
              "inputs": event_inputs(200, 3029)})


# --- Field_Clear (server 006C03C0): a field full of text, its cursor, scroll and width, cleared
from harness import OBJECTS as _OBJ
_FIELD_CLEAR = _OBJ + 0x6000


def field_full(cursor, scroll, width):
    def run(w):
        w.write(_FIELD_CLEAR, struct.pack("<iiiifi", cursor, scroll, width, 300, 16.0, 1) + b"x" * 256 + b"tail")
    return run


CASES.append({"name": "Field_Clear", "ret": "void", "builds": SERVER,
              "inputs": [{"args": [_FIELD_CLEAR], "setup": field_full(c, s, wd)}
                         for c, s, wd in ((5, 2, 40), (0, 0, 0), (255, 200, 256))]})


# -- Com_UseRawUDP (server: the Store inlines it, covered by test_partyhost.py's Store cases): whether the client
# platform (the server's g_clientPlatform) is the Xbox 360
G_CLIENT_PLATFORM = 0x07AC40C8


def platform_input(platform):
    return {"args": [], "setup": lambda w: w.u32(G_CLIENT_PLATFORM, platform)}


CASES += [{"name": "Com_UseRawUDP", "ret": "bool", "builds": SERVER,
           "inputs": [platform_input(p) for p in (0, 1, 2, 3, 4, -1, 0x102)]}]
