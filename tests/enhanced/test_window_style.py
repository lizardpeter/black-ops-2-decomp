"""P0119 (B0062, B0064): the window's style and the buffers after a monitor change (Store MP).

- R_UpdateWindowStyle's windowed style has WS_MINIMIZEBOX; the borderless and fullscreen styles are the original's.
- R_InitHardware gives the window that style at start-up in windowed mode.
- Exclusive fullscreen moved to another monitor always has its buffers made again.
"""
import faithful_cases as F
import test_r_state as rs

PATCH = "P0119"
BUILDS = ["t6mp_msstore"]  # test_r_state.py's machines are the MP build's
NEED_RESIZE = 0x1427F2205


def check_window_style(ctx):
    c = F.case(rs, "R_UpdateWindowStyle")
    windowed = 0
    for i, inp in enumerate(c["inputs"]):
        want, got = (F.outcome(ctx, F.run(ctx, fn("R_UpdateWindowStyle"), c, inp["args"], inp["setup"]))
                     for fn in (ctx.original, ctx.enhanced))
        assert not isinstance(want[0], str) and got[0] == want[0] and got[3] == want[3], i
        assert set(got[2]) == set(want[2]), i
        # the fakes log what Windows is asked for: only the style's third byte differs, C8 0000 to CA 0000
        diff = [(want[2][a], got[2][a]) for a in want[2] if got[2][a] != want[2][a]]
        assert set(diff) <= {(b"\xC8", b"\xCA")}, (i, diff)
        assert len(diff) in (0, 2), (i, diff)  # AdjustWindowRectEx and SetWindowLongA
        windowed += bool(diff)
    assert windowed >= 5, windowed


def check_style_at_start(ctx):
    c = F.case(rs, "R_InitHardware")
    for mode, count in ((0, 1), (1, 0), (2, 1), (None, 1)):
        got = F.run(ctx, ctx.enhanced("R_InitHardware"), c, c["inputs"][0]["args"], rs.init_hardware_setup(fullscreen=mode))
        assert got[0] == 1, (mode, got[0])
        style = ctx.hooks({"R_UpdateWindowStyle": None})
        assert sum(1 for x in got[3] if x[0] in style) == count, (mode, got[3])


def check_buffers_after_a_monitor_change(ctx):
    import test_display_modes as dm
    c = F.case(rs, "R_CheckAndApplyVidRestart")
    for name, want in (("original", b"\0"), ("enhanced", b"\1")):
        ctx.imports(dict(c["imports"], **dm.NO_MONITOR))
        got = ctx.m.call(getattr(ctx, name)("R_CheckAndApplyVidRestart"), [], "void",
                         rs.vid_restart_setup(monitor=(1, 2), fullscreen=(1, 1)), ctx.hooks(c["fakes"]),
                         ctx.hooks(c["observe"]))
        assert got[0] is None, got[0]
        assert got[2].get(NEED_RESIZE) == want, (name, got[2].get(NEED_RESIZE))


CHECKS = [check_window_style, check_style_at_start, check_buffers_after_a_monitor_change]
