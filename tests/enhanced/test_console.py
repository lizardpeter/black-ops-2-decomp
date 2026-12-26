"""P0026: the developer console takes keys again (Store build).

The enhanced Com_EventLoop is the Store's (14039BC20) with the console's input put back. Each check queues events
(Sys_GetEvent faked), fakes the Store's CL_KeyEvent (it sets the key's down and repeat counts, and for the console
key with Shift toggles the output window, as the Store's does), and observes what the console gets:
- ` or ~ pressed (first press) toggles the console; with Shift the Store's output toggle is undone and the server's
  done (opening the console first when closed), except that an open console showing its output closes (B0133); a repeat, a release, and sv_disableClientConsole outside a local
  server do nothing;
- a key down with the console's catcher goes to Console_Key; Escape, a release, location selection, or no console
  don't;
- a typed character with the console's catcher goes to the console's line (backspace first cancels a completion);
  with the chat line's, to the chat field; with no catcher and disconnected, to the console's line.
"""
from store_globals import at  # Store MP globals at the build under test
import struct

from unicorn import x86_const as x86

from test_mouse import _map

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0026"
UI_FLAGS, KEY_CATCHERS, CONN_STATE = at(0x140E61790), at(0x140E61790) + 4, at(0x140E61798)
KEYS = at(0x140E5D240) + 0x124  # playerKeys[0].keys: down, repeats (0x10 apart)
OUTPUT_VISIBLE = at(0x143C133F0) + 0x10254
SV_RUNNING, SV_DISABLE_CLIENT_CONSOLE = at(0x141F048F0), at(0x14210A6A8)
SCRATCH = 0x31000000
DVARS = SCRATCH + 0x8000
S = {}


def rcx(mu):
    return mu.reg_read(x86.UC_X86_REG_RCX)


def rdx(mu):
    return mu.reg_read(x86.UC_X86_REG_RDX)


def get_event(mu):
    out = rcx(mu)
    ev = S["queue"].pop(0) if S["queue"] else (0, 0, 0, 0)
    mu.mem_write(out, struct.pack("<iiiiiiQ", ev[0], ev[1], ev[2], ev[3], 0, 0, 0))
    return out


def key_event(mu):
    key, down = rdx(mu) & 0xFFFFFFFF, mu.reg_read(x86.UC_X86_REG_R8) & 0xFFFFFFFF
    S["calls"].append(("CL_KeyEvent", key, down))
    if down:
        S["repeats"][key] = S["repeats"].get(key, 0) + 1
    else:
        S["repeats"][key] = 0
    mu.mem_write(KEYS + 0x10 * key, struct.pack("<ii", down, S["repeats"][key]))
    if down and key in (0x60, 0x7E) and S["repeats"][key] == 1 and S["shift"]:
        visible = mu.mem_read(OUTPUT_VISIBLE, 1)[0]
        mu.mem_write(OUTPUT_VISIBLE, bytes([0 if visible else 1]))


def record(name, *regs):
    def fake(mu):
        S["calls"].append((name,) + tuple(mu.reg_read(r) & 0xFFFFFFFF for r in regs))
        return S["returns"].get(name, 0)
    return fake


def setup(events, catchers, shift=False, repeats=None, running=0, disable=0, state=0, visible=0):
    def run(w):
        S.update(queue=list(events), calls=[], shift=shift, repeats=dict(repeats or {}), returns=S.get("returns", {}))
        w.write(UI_FLAGS, struct.pack("<iii", 1, catchers, state))
        w.write(KEYS + 0x10 * 0xA0, struct.pack("<ii", 1 if shift else 0, 1 if shift else 0))
        w.write(OUTPUT_VISIBLE, bytes([visible]))
        for i, (ptr, value) in enumerate(((SV_RUNNING, running), (SV_DISABLE_CLIENT_CONSOLE, disable))):
            dvar = bytearray(0x60)
            struct.pack_into("<i", dvar, 0x18, 1)  # DVAR_TYPE_BOOL
            dvar[0x20] = value
            w.write(DVARS + 0x100 * i, bytes(dvar))
            w.write(ptr, struct.pack("<Q", DVARS + 0x100 * i))
    return run


# the enhanced DLL's own functions (not exported): hooked at their addresses in its map
INTERNAL = ("Con_RegisterDvars_Enhanced", "Con_ToggleConsole", "Con_ToggleConsoleOutput", "Con_IsActive", "Console_Key",
            "CL_ConsoleCharEvent", "Con_CancelAutoComplete")


PACKETS = ("Com_ServerPacketEvent", "Com_ClientPacketEvent")


def loop(ctx, events, catchers, returns=None, **kw):
    S["returns"] = returns or {}
    dll = _map(ctx)
    spec = {
        "Sys_GetEvent": get_event, "CL_KeyEvent": key_event, "Com_ClientPacketEvent": record("Com_ClientPacketEvent"), "Com_ServerPacketEvent": record("Com_ServerPacketEvent"),
        "Con_RegisterDvars_Enhanced": lambda mu: None,
        "Con_ToggleConsole": record("Con_ToggleConsole"), "Con_ToggleConsoleOutput": record("Con_ToggleConsoleOutput"),
        "Con_IsActive": record("Con_IsActive", x86.UC_X86_REG_RCX),
        "Console_Key": record("Console_Key", x86.UC_X86_REG_RDX),
        "CL_ConsoleCharEvent": record("CL_ConsoleCharEvent", x86.UC_X86_REG_RDX),
        "Con_CancelAutoComplete": record("Con_CancelAutoComplete"),
        "Field_CharEvent": record("Field_CharEvent", x86.UC_X86_REG_R9),
        "UI_KeyEvent": record("UI_KeyEvent", x86.UC_X86_REG_RDX),
        "store_LUI_CharEvent": record("store_LUI_CharEvent", x86.UC_X86_REG_RDX),
        "Cbuf_AddText": record("Cbuf_AddText"), "Com_Error": record("Com_Error"),
    }
    for name in INTERNAL:
        va = next(a for n, a in dll.items() if n.startswith("?" + name + "@@"))
        spec[va] = spec.pop(name)
    fakes = ctx.hooks(spec)
    r = ctx.m.call(ctx.enhanced("Com_EventLoop"), [], "void", setup(events, catchers, **kw), fakes, {})
    assert not isinstance(r[0], str), r[0]
    visible = r[2].get(OUTPUT_VISIBLE)
    if isinstance(visible, (bytes, bytearray)):
        visible = visible[0]
    S["packets"] = [c[0] for c in S["calls"] if c[0] in PACKETS]
    return [c for c in S["calls"] if c[0] != "CL_KeyEvent" and c[0] not in PACKETS], visible


KEY, CHAR = 1, 2


def check_stale_server_packets_dropped(ctx):
    """P0196 (B0878): with no server running, what is left in the server's queue is dropped once a pass, before the
    client's packets; with one running, that queue is the server thread's alone."""
    for running, packets in ((0, ["Com_ServerPacketEvent", "Com_ClientPacketEvent"]), (1, ["Com_ClientPacketEvent"])):
        loop(ctx, [], 0, running=running)
        assert S["packets"] == packets, (running, S["packets"])


def check_console_key_toggles(ctx):
    calls, _ = loop(ctx, [(0, KEY, 0x60, 1)], 0)
    assert calls == [("Con_ToggleConsole",)], calls
    calls, _ = loop(ctx, [(0, KEY, 0x7E, 1)], 1)
    assert calls == [("Con_ToggleConsole",)], calls
    calls, _ = loop(ctx, [(0, KEY, 0x60, 1)], 0, repeats={0x60: 1})  # a repeat
    assert calls == [], calls
    calls, _ = loop(ctx, [(0, KEY, 0x60, 0)], 1)  # a release
    assert calls == [], calls
    calls, _ = loop(ctx, [(0, KEY, 0x60, 1)], 0, disable=1)  # sv_disableClientConsole, no local server
    assert calls == [], calls
    calls, _ = loop(ctx, [(0, KEY, 0x60, 1)], 0, disable=1, running=1)  # a local server
    assert calls == [("Con_ToggleConsole",)], calls
    calls, _ = loop(ctx, [(0, KEY, 0x60, 1)], 1, disable=1)  # the console already open
    assert calls == [("Con_ToggleConsole",)], calls


def check_shift_console_key_opens_output(ctx):
    calls, visible = loop(ctx, [(0, KEY, 0x60, 1)], 0, shift=True, returns={"Con_IsActive": 0})
    assert calls == [("Con_IsActive", 0), ("Con_ToggleConsole",), ("Con_ToggleConsoleOutput",)], calls
    assert visible in (None, 0), f"the Store's own toggle left the output at {visible}"
    # open with the output hidden: the output is shown
    calls, visible = loop(ctx, [(0, KEY, 0x60, 1)], 1, shift=True, returns={"Con_IsActive": 1}, visible=0)
    assert calls == [("Con_IsActive", 0), ("Con_ToggleConsoleOutput",)], calls
    assert visible in (None, 0), f"the Store's own toggle left the output at {visible}"
    # open with the output showing: B0133, the console closes (the same key opens and closes it)
    calls, visible = loop(ctx, [(0, KEY, 0x7E, 1)], 1, shift=True, returns={"Con_IsActive": 1}, visible=1)
    assert calls == [("Con_IsActive", 0), ("Con_ToggleConsole",)], calls
    assert visible in (None, 1), f"the Store's own toggle left the output at {visible}"


def check_keys_reach_console_key(ctx):
    calls, _ = loop(ctx, [(0, KEY, ord("a"), 1)], 1)
    assert calls == [("Console_Key", ord("a"))], calls
    calls, _ = loop(ctx, [(0, KEY, 13, 1), (0, KEY, 9, 1)], 1)
    assert calls == [("Console_Key", 13), ("Console_Key", 9)], calls
    for key, down, catchers in ((27, 1, 1), (ord("a"), 0, 1), (ord("a"), 1, 0), (ord("a"), 1, 5), (ord("a"), 1, 8)):
        calls, _ = loop(ctx, [(0, KEY, key, down)], catchers)
        assert calls == [], f"key {key} down {down} catchers {catchers}: {calls}"


def check_characters(ctx):
    calls, _ = loop(ctx, [(0, CHAR, ord("x"), 0)], 1)
    assert calls == [("CL_ConsoleCharEvent", ord("x"))], calls
    calls, _ = loop(ctx, [(0, CHAR, 8, 0)], 1, returns={"Con_CancelAutoComplete": 1})
    assert calls == [("Con_CancelAutoComplete",)], calls
    calls, _ = loop(ctx, [(0, CHAR, 8, 0)], 1, returns={"Con_CancelAutoComplete": 0})
    assert calls == [("Con_CancelAutoComplete",), ("CL_ConsoleCharEvent", 8)], calls
    calls, _ = loop(ctx, [(0, CHAR, ord("`"), 0), (0, CHAR, ord("~"), 0)], 1)
    assert calls == [], calls
    calls, _ = loop(ctx, [(0, CHAR, ord("x"), 0)], 0x20)
    assert calls == [("Field_CharEvent", ord("x"))], calls
    calls, _ = loop(ctx, [(0, CHAR, ord("x"), 0)], 8)
    assert calls == [("UI_KeyEvent", ord("x") | 0x400)], calls
    calls, _ = loop(ctx, [(0, CHAR, ord("x"), 0)], 0, state=0)
    assert calls == [("CL_ConsoleCharEvent", ord("x"))], calls
    calls, _ = loop(ctx, [(0, CHAR, ord("x"), 0)], 0, state=9)
    assert calls == [], calls


CHECKS = [check_stale_server_packets_dropped, check_console_key_toggles, check_shift_console_key_opens_output, check_keys_reach_console_key,
          check_characters]
