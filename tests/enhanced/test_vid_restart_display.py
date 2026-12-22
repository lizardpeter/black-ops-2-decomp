"""P0042 (B0060): after a video restart the settings match what the display did (Store MP).

R_CheckAndApplyVidRestart in the enhanced build, with tests/differential/test_r_state.py's machines and a swap chain
whose fullscreen state follows SetFullscreenState and R_SetFullscreenOutput unless refused (display_follows):
- when every change takes: the original's dvar changes, window styles and exe writes (test_refresh_rate.py's
  check_vid_restart compares the rest);
- into exclusive fullscreen refused (the window not in front): r_fullscreen goes back to what it was, the window is
  restyled for it and its buffers resized, where the original keeps 1 with the swap chain windowed;
- out of exclusive fullscreen refused: r_fullscreen back to 1;
- a new mode ResizeTarget refused: r_mode back to the old one;
- exclusive fullscreen moved to another monitor with the way back in refused: r_fullscreen 0, the window as it is.
"""
import struct

BUILDS = ["t6mp_msstore"]  # test_r_state.py's machines are the MP build's
PATCH = "P0042"
GET_FS, SET_FS, RESIZE = ("IDXGISwapChain", 11 * 8), ("IDXGISwapChain", 10 * 8), ("IDXGISwapChain", 14 * 8)
NEED_RESIZE = 0x1427F2205


def display_follows(setup, refuse_set=False, refuse_resize=False):
    """The machine, its swap chain in exclusive fullscreen when r_fullscreen's current value is 1 (an int dvar), and
    following SetFullscreenState and R_SetFullscreenOutput (both refused with refuse_set)."""
    import test_r_state as rs
    state = {}

    def run(w):
        setup(w)
        model = w.m._com
        state["fs"] = struct.unpack("<i", bytes(w.m.mu.mem_read(rs.VID_DVARS + 0x20, 4)))[0] == 1
        model.sigs[GET_FS] = "pp"

        def set_fs(call):
            if refuse_set:
                return 0x887A0022  # DXGI_ERROR_NOT_CURRENTLY_AVAILABLE
            state["fs"] = call.arg(0) != 0
            return 0

        def get_fs(call):
            call.write(call.arg(0), struct.pack("<i", int(state["fs"])))
            return 0
        model.results[SET_FS] = set_fs
        model.results[GET_FS] = get_fs
        model.results[RESIZE] = lambda call: 0x887A0001 if refuse_resize else 0
    return run, state


def fakes(state, refuse_set=False, refuse_enter=False):
    """The faithful case's fakes, with R_SetFullscreenOutput switching the swap chain and every dvar set recorded in
    state["sets"] as (dvar address, the value's first four bytes)."""
    import test_r_state as rs
    from unicorn import x86_const as X
    case = next(c for c in rs.CASES if c["name"] == "R_CheckAndApplyVidRestart")
    state.setdefault("sets", [])

    def set_output(mu):
        if not refuse_set and not refuse_enter:
            state["fs"] = True

    def set_variant(mu):
        state["sets"].append((mu.reg_read(X.UC_X86_REG_RCX), bytes(mu.mem_read(mu.reg_read(X.UC_X86_REG_RDX), 4))))
        return case["fakes"]["Dvar_SetVariant"](mu)

    def set_int(mu):
        state["sets"].append((mu.reg_read(X.UC_X86_REG_RCX), struct.pack("<I", mu.reg_read(X.UC_X86_REG_RDX) & 0xFFFFFFFF)))
    return dict(case["fakes"], R_SetFullscreenOutput=set_output, Dvar_SetVariant=set_variant,
                Dvar_SetIntFromSource=set_int), case


def run(ctx, fn, kw, refuse_set=False, refuse_resize=False, refuse_enter=False):
    import test_r_state as rs
    import test_display_modes as dm
    setup, state = display_follows(rs.vid_restart_setup(**kw), refuse_set, refuse_resize)
    fk, case = fakes(state, refuse_set, refuse_enter)
    ctx.imports(dict(case["imports"], **dm.NO_MONITOR))
    got = ctx.m.call(fn, [], "void", setup, ctx.hooks(fk), ctx.hooks(case["observe"]))
    assert not isinstance(got[0], str), got[0]
    # each dvar's value after the call: its last set, else what it held (object memory isn't journaled)
    values = []
    for i, name in enumerate(("fullscreen", "aa", "mode", "monitor")):
        sets = [v for d, v in state["sets"] if d == rs.VID_DVARS + 0x80 * i]
        values.append(sets[-1] if sets else struct.pack("<i", kw.get(name, (0, 0) if i == 0 else (1, 1) if i != 2
                                                                         else (3, 3))[0]))
    return got + (values,)


def current(got, index, _=None):
    """A dvar's current value (r_fullscreen 0, r_aaSamples 1, r_mode 2, r_monitor 3) after the call."""
    return got[-1][index]


def styles(ctx, got):
    up = ctx.hooks({"R_UpdateWindowStyle": ""})
    return sum(1 for c in got[3] if isinstance(c[0], int) and c[0] in up)


def check_refused_switch_into_fullscreen(ctx):
    enhanced, original = ctx.enhanced("R_CheckAndApplyVidRestart"), ctx.original("R_CheckAndApplyVidRestart")
    for before in (0, 2):
        kw = {"fullscreen": (before, 1)}
        want = run(ctx, original, kw, refuse_set=True)
        got = run(ctx, enhanced, kw, refuse_set=True)
        assert current(want, 0, None) == struct.pack("<i", 1), current(want, 0, None)  # the original keeps 1
        assert current(got, 0, None) == struct.pack("<i", before), (before, current(got, 0, None))
        assert styles(ctx, got) == styles(ctx, want) + 1, (styles(ctx, got), styles(ctx, want))
        assert got[2].get(NEED_RESIZE) == b"\1"


def check_refused_switch_out_of_fullscreen(ctx):
    for after in (0, 2):
        got = run(ctx, ctx.enhanced("R_CheckAndApplyVidRestart"), {"fullscreen": (1, after)}, refuse_set=True)
        assert current(got, 0, None) == struct.pack("<i", 1), (after, current(got, 0, None))


def check_refused_mode(ctx):
    got = run(ctx, ctx.enhanced("R_CheckAndApplyVidRestart"), {"mode": (3, 5)}, refuse_resize=True)
    assert current(got, 2, None) == struct.pack("<i", 3), current(got, 2, None)
    got = run(ctx, ctx.enhanced("R_CheckAndApplyVidRestart"), {"mode": (3, 5)})
    assert current(got, 2, None) == struct.pack("<i", 5), current(got, 2, None)


def check_changes_that_take_are_the_originals(ctx):
    import test_r_state as rs
    enhanced, original = ctx.enhanced("R_CheckAndApplyVidRestart"), ctx.original("R_CheckAndApplyVidRestart")
    kept = ctx.hooks({"Dvar_SetVariant": "", "Dvar_SetIntFromSource": "", "R_UpdateWindowStyle": "",
                      "R_StoreWindowSettings": ""})
    pick = lambda got: [(ctx.canon.code(c[0]),) + tuple(c[1:]) for c in got[3] if isinstance(c[0], int) and c[0] in kept]
    exe = lambda got: {k: v for k, v in ctx.canon.writes(got[2]).items() if 0x140000000 <= k < 0x180000000}
    for kw in ({"fullscreen": (0, 1)}, {"fullscreen": (1, 0)}, {"fullscreen": (0, 2)}, {"fullscreen": (2, 1)},
               {"mode": (3, 5)}, {"fullscreen": (0, 1), "mode": (3, 5)}, {"monitor": (1, 2), "fullscreen": (1, 1)},
               {"aa": (1, 4)}, {}):
        want, got = run(ctx, original, kw), run(ctx, enhanced, kw)
        assert pick(got) == pick(want), (kw, pick(got), pick(want))
        was, now = exe(want), exe(got)
        if "monitor" in kw:  # P0119: the buffers are made again whatever else changed
            assert now.pop(NEED_RESIZE) == b"\1"
            was.pop(NEED_RESIZE)
        assert now == was, kw
    del rs


def check_refused_return_after_a_monitor_move(ctx):
    """Exclusive fullscreen moved to another monitor goes out and in again; when only the way back in is refused the
    window is left windowed, and r_fullscreen says so (0) where the original keeps 1."""
    kw = {"monitor": (1, 2), "fullscreen": (1, 1)}
    want = run(ctx, ctx.original("R_CheckAndApplyVidRestart"), kw, refuse_enter=True)
    got = run(ctx, ctx.enhanced("R_CheckAndApplyVidRestart"), kw, refuse_enter=True)
    assert current(want, 0) == struct.pack("<i", 1), current(want, 0)
    assert current(got, 0) == struct.pack("<i", 0), current(got, 0)


CHECKS = [check_refused_return_after_a_monitor_move, check_refused_switch_into_fullscreen, check_refused_switch_out_of_fullscreen, check_refused_mode,
          check_changes_that_take_are_the_originals]
