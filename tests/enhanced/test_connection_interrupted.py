"""P0036 (B0001): "Connection interrupted" measures time, not frames (Store MP and ZM).

CG_DrawDisconnect in the enhanced build against the original, with tests/differential/test_cg_draw_net_mp.py's fakes
and memory:
- the same decision and the same calls and writes as the original for each of that test's inputs, once the ring's
  newest command is exactly the window (2116 ms) after the command 127 back, where the two tests ask the same
  question (except a cmdNumber within 127 of the int range's end, where the original's index wraps into a Com_Error
  and the enhanced build's doesn't): every early return (restart, demo, migration, screenshot render, the Zombies pause), the map_restart guard,
  the text's placement and width;
- a ring filled at a steady frame rate (30 to 3000 FPS) with the server acknowledging input some time ago: the warning
  shows exactly when that is more than the window, at every frame rate, where the original's window is 127 frames;
- at 60 FPS the two agree away from the window's last millisecond.
"""
import test_cg_draw_net_mp as dn

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0036"
WINDOW = 127 * 1000 // 60  # 2116 ms
NOW = 500000


def run(ctx, fn, p):
    ctx.imports(dn.IMPORTS)
    got = ctx.m.call(fn, [0], "void", dn.setup(ctx.build, p), ctx.hooks(dn.fakes(ctx.build)),
                     ctx.hooks(dn.observe(ctx.build)))
    assert not isinstance(got[0], str), got[0]
    return got


def canon(ctx, calls):
    return [(ctx.canon.code(c[0]),) + tuple(c[1:]) for c in calls]


def drawn(ctx, got):
    pic = ctx.hooks({"UI_DrawHandlePic": ""})
    return any(c[0] in pic for c in got[3])


def check_same_as_original_where_the_windows_agree(ctx):
    original, enhanced = ctx.original("CG_DrawDisconnect"), ctx.enhanced("CG_DrawDisconnect")
    shown = 0
    for p in dn.params():
        p = dict(p, ring=list(p["ring"]))
        oldest = (p["cmdNumber"] + 1) & 0x7F
        newest = p["cmdNumber"] & 0x7F
        p["ring"][newest] = (p["ring"][oldest] + WINDOW + 0x80000000) % (1 << 32) - 0x80000000
        want, got = run(ctx, original, p), run(ctx, enhanced, p)
        if p["cmdNumber"] < -0x80000000 + 127:
            # the original's cmdNumber - 127 wraps to a later command: CL_GetUserCmd's Com_Error, then the newest
            # command; the enhanced build asks only for the newest (no wrap, no error)
            error = ctx.hooks({"Com_Error": ""})
            assert any(c[0] in error for c in want[3]) and not any(c[0] in error for c in got[3]), p
            continue
        assert canon(ctx, got[3]) == canon(ctx, want[3]), (p, got[3], want[3])
        assert ctx.canon.writes(got[2]) == ctx.canon.writes(want[2]), p
        shown += drawn(ctx, got)
    assert shown > 100, f"only {shown} inputs draw the warning"


def steady(fps, lag, cmd_number=5000):
    """A ring filled at fps with integer millisecond frames up to NOW, the server's last acknowledged command lag ago."""
    p = dict(dn.params()[0])
    ring = [0] * 128
    for back in range(128):
        ring[(cmd_number - back) & 0x7F] = NOW - (back * 1000) // fps
    p.update(cmdNumber=cmd_number, ring=ring, time=NOW, commandTime=NOW - lag, oldest=ring[(cmd_number + 1) & 0x7F])
    return p


def check_window_is_time_at_every_frame_rate(ctx):
    original, enhanced = ctx.original("CG_DrawDisconnect"), ctx.enhanced("CG_DrawDisconnect")
    for fps in (30, 60, 144, 240, 500, 1000, 3000):
        for lag in (0, 50, 100, 150, 300, 1000, 2000, WINDOW - 1, WINDOW, WINDOW + 1, 2500, 10000):
            got = drawn(ctx, run(ctx, enhanced, steady(fps, lag)))
            assert got == (lag > WINDOW), (fps, lag, got)
    # the fault being fixed: a healthy 150 ms round trip shows the original's warning at 1000 FPS
    assert drawn(ctx, run(ctx, original, steady(1000, 150)))
    assert not drawn(ctx, run(ctx, enhanced, steady(1000, 150)))


def check_sixty_fps_is_unchanged(ctx):
    original, enhanced = ctx.original("CG_DrawDisconnect"), ctx.enhanced("CG_DrawDisconnect")
    for lag in list(range(0, 2100, 150)) + [2200, 3000, 10000]:
        want = drawn(ctx, run(ctx, original, steady(60, lag)))
        got = drawn(ctx, run(ctx, enhanced, steady(60, lag)))
        assert got == want, (lag, got, want)


CHECKS = [check_same_as_original_where_the_windows_agree, check_window_is_time_at_every_frame_rate,
          check_sixty_fps_is_unchanged]
